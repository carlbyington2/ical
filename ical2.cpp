#include <libical/ical.h>

#include <assert.h>
#include <stdlib.h>
#include <cstring>
#include <iostream>
#include <vector>
#include <unicode/ucal.h>
#include <unicode/ustring.h>
#include <unicode/timezone.h>
#include <unicode/unistr.h>
#include <iostream>
#include <string>
#include <map>

#include "ical.h"
#include "cal_tcl.h"
#include "arrays.h"
#include "calfile.h"
#include "calendar.h"
#include "item.h"
#include "dateeditor.h"
#include "lexer.h"

// libical 4 made recurrence rules reference counted (passed by pointer)
// and the BY* rule parts dynamically sized arrays; these macros hide the
// difference to libical 3, where they are fixed-size arrays terminated
// by ICAL_RECURRENCE_ARRAY_MAX.
#if ICAL_CHECK_VERSION(4, 0, 0)
#define BY_LEN(r, part, field) ((r)->by[part].size)
#define BY_AT(r, part, field, i) ((r)->by[part].data[i])
#else
static int by_len(const short *a, int max) {
    int n = 0;
    while ((n < max) && (a[n] != ICAL_RECURRENCE_ARRAY_MAX)) n++;
    return n;
}
#define BY_LEN(r, part, field) by_len((r)->field, (int)(sizeof((r)->field) / sizeof((r)->field[0])))
#define BY_AT(r, part, field, i) ((r)->field[i])
#endif

std::map<std::string, Item*> items;     // uid -> item
Calendar* calendar = NULL;              // calendar we are working on

std::string TranslateWindowsToIana(const char *windowsZoneName) {
    // test if already an iana zone name
    if (strstr(windowsZoneName, "/")) return std::string(windowsZoneName);

    // no, convert to iana
    icu::UnicodeString winZone(windowsZoneName);
    icu::UnicodeString ianaZone;
    UErrorCode status = U_ZERO_ERROR;

    // Query CLDR mapping via ICU
    // The second parameter specifies the region filter.
    // Passing "001" or an empty string returns the primary/default IANA zone.
    icu::TimeZone::getIDForWindowsID(winZone, "", ianaZone, status);

    std::string ianaStr;
    if (U_SUCCESS(status) && !ianaZone.isEmpty()) {
        ianaZone.toUTF8String(ianaStr);
    }
    return ianaStr;
}

// Return the date of the COUNT'th occurrence of the rule.  If the rule
// ends with fewer than COUNT occurrences, return the last occurrence.
// If it has no occurrences at all, or no iterator can be created for it,
// return start, so that the imported item is not repeated forever.
struct icaltimetype count_to_until(struct icalrecurrencetype *recur, struct icaltimetype start) {
#if ICAL_CHECK_VERSION(4, 0, 0)
    icalrecur_iterator *ritr = icalrecur_iterator_new(recur, start);
#else
    icalrecur_iterator *ritr = icalrecur_iterator_new(*recur, start);
#endif
    struct icaltimetype final_occurrence = start;
    if (ritr == NULL) return final_occurrence;
    int count = recur->count;
    int index = 0;
    struct icaltimetype next = icalrecur_iterator_next(ritr);
    while ((index < count) && !icaltime_is_null_time(next)) {
        index++;
        final_occurrence = next;
        if (index == count) break;
        next = icalrecur_iterator_next(ritr);
    }
    icalrecur_iterator_free(ritr);
    return final_occurrence;
}

char *read_stream(char *s, size_t size, void *d)
{
    return fgets(s, (int)size, (FILE *)d);
}

char *get_property(icalcomponent* comp, icalproperty_kind prop) {
    char *rc = NULL;
    icalproperty *pr = icalcomponent_get_first_property(comp, prop);
    if (pr) rc = icalproperty_get_value_as_string_r(pr);
    return rc;
}

std::string get_tzid(icalcomponent* comp, char *dtstart) {
    icalproperty *pr = icalcomponent_get_first_property(comp, ICAL_DTSTART_PROPERTY);
    if (pr) {
        icalparameter *pa = icalproperty_get_first_parameter(pr, ICAL_TZID_PARAMETER);
        if (pa) return TranslateWindowsToIana(icalparameter_get_tzid(pa));
    }
    if (dtstart && (dtstart[strlen(dtstart)-1] == 'Z')) return "Etc/UTC";
    return "<Local>";
}

int get_duration(icalcomponent* comp) {
    // in minutes
    int rc = 0;
    struct icaldurationtype duration = icalcomponent_get_duration(comp);
    if (!icaldurationtype_is_null_duration(duration)) {
#if ICAL_CHECK_VERSION(4, 0, 0)
        rc = icaldurationtype_as_utc_seconds(duration);
#else
        rc = icaldurationtype_as_int(duration);
#endif
    }
    return rc / 60;
}

// returns NULL if comp has no RRULE; with libical 4 the rule belongs to
// the property, with libical 3 it is copied into storage
struct icalrecurrencetype *get_rrule(icalcomponent* comp, struct icalrecurrencetype &storage) {
    icalproperty *pr = icalcomponent_get_first_property(comp, ICAL_RRULE_PROPERTY);
    if (!pr) return NULL;
#if ICAL_CHECK_VERSION(4, 0, 0)
    (void)storage;
    return icalproperty_get_rrule(pr);
#else
    storage = icalproperty_get_rrule(pr);
    return &storage;
#endif
}

std::string get_exdate(icalcomponent* comp) {
    std::string rc;
    icalproperty *pr = icalcomponent_get_first_property(comp, ICAL_EXDATE_PROPERTY);
    while (pr) {
        struct icaltimetype exdate = icalproperty_get_exdate(pr);
        char d[40];
        snprintf(d, sizeof(d), "Deleted %d/%d/%d\n", exdate.day, exdate.month, exdate.year);
        std::string dd(d);
        rc.append(dd);
        pr = icalcomponent_get_next_property(comp, ICAL_EXDATE_PROPERTY);
    }
    return rc;
}

void output(const char *key, const char *value) {
    if (value[0] == '[') printf("%s %s", key, value);
    else                 printf("%s [%s]\n", key, value);
}

void output(const char *key) {
    printf("%s", key);
}

// Apply a native ical date specification, e.g. "Single 16/12/2026 End",
// to the item by parsing it exactly as a "Dates [...]" entry in a
// calendar file would be parsed.
void set_dates(Item* item, const std::string& spec) {
    charArray buf;
    buf.concat(spec.c_str(), (int)spec.length());
    Lexer lex(&buf);
    item->Parse(&lex, "Dates");
}

int round(int v, int d) {
    int half = d / 2;
    return ((v + half) / d) * d;
}

std::string get_weekdays(const struct icalrecurrencetype *recur, int& nth) {
    std::string wdays = "";
    const std::string day_names[] = {"", "1", "2", "3", "4", "5", "6", "7"};
    for (int i=0; i<BY_LEN(recur, ICAL_BY_DAY, by_day); i++) {
        // Extract the day part by decoding the encoded short int
        icalrecurrencetype_weekday day = icalrecurrencetype_day_day_of_week(BY_AT(recur, ICAL_BY_DAY, by_day, i));
        if (day >= 1 && day <= 7) {
            if (!wdays.empty()) {
                wdays += " ";
            }
            wdays += day_names[day];
            nth = icalrecurrencetype_day_position(BY_AT(recur, ICAL_BY_DAY, by_day, i));
        }
    }
    return wdays;
}

// true iff any BYDAY entry carries an ordinal, e.g. 2TH or -1TH
bool byday_has_ordinal(const struct icalrecurrencetype *recur) {
    for (int i=0; i<BY_LEN(recur, ICAL_BY_DAY, by_day); i++) {
        if (icalrecurrencetype_day_position(BY_AT(recur, ICAL_BY_DAY, by_day, i)) != 0) return true;
    }
    return false;
}

// the weekday of dt in ical numbering, Sunday = 1 .. Saturday = 7
std::string weekday_of(struct icaltimetype dt) {
    return std::to_string(icaltime_day_of_week(dt));
}

void traverse_components(icalcomponent* comp, int depth) {
    if (!comp) return;

    icalcomponent_kind kind = icalcomponent_isa(comp);
    if ((kind == ICAL_VEVENT_COMPONENT) ||
        (kind == ICAL_VJOURNAL_COMPONENT) ||
        (kind == ICAL_VTODO_COMPONENT)) {
        const char *uid                 = icalcomponent_get_uid(comp);
        char *dtstamp                   = get_property(comp, ICAL_DTSTAMP_PROPERTY);
        const char *summary             = icalcomponent_get_summary(comp);
        char *dtstart                   = get_property(comp, ICAL_DTSTART_PROPERTY);
        std::string tzid                = get_tzid(comp, dtstart);
        struct icaltimetype dt          = icalcomponent_get_dtstart(comp);
        int   duration                  = get_duration(comp);
        struct icalrecurrencetype rrule_storage{};
        struct icalrecurrencetype *recur = get_rrule(comp, rrule_storage);
        bool  have_rrule = (recur != NULL);
        enum icalproperty_status status = icalcomponent_get_status(comp);
        if (uid && dtstamp && summary && dtstart) {
            auto it = items.find(std::string(uid));
            if (it != items.end()) {
                // we already have an item matching uid
                Item* item = it->second;
                const char* lm = item->GetLastModified();
                if (strcmp(lm, dtstamp) >= 0) {
                    // our last modified is >= the dtstamp on the incoming item, ignore it
                    free(dtstamp);
                    free(dtstart);
                    return;
                } else {
                    // our last modified is < the dtstamp on the incoming item
                    // delete our old version
                    calendar->Remove(item);
                    items.erase(it);
                }
            }
            // also delete the other parts of an old version that was split
            // into one item per weekday (see split_days below)
            std::string prefix = std::string(uid) + "#";
            auto p = items.lower_bound(prefix);
            while ((p != items.end()) && (p->first.compare(0, prefix.length(), prefix) == 0)) {
                calendar->Remove(p->second);
                p = items.erase(p);
            }
        }
        if (uid && dtstamp && summary && dtstart) {
            // build start from dtstart time
            char start[20];
            snprintf(start, sizeof(start), "%d", round(dt.hour*60 + dt.minute,15));
            // build firstday from dtstart date
            char firstday[20];
            snprintf(firstday, sizeof(firstday), "%d/%d/%d", dt.day, dt.month, dt.year);
            // build length from duration
            char length[20];
            snprintf(length, sizeof(length), "%d", round(duration,15));
            // build dates from dtstart date and rrule
            std::string dates;
            std::vector<std::string> split_days;    // per weekday date sets
            std::string tail;                       // Start/Finish/Deleted
            if (have_rrule &&
                ((recur->freq == ICAL_DAILY_RECURRENCE) ||
                 (recur->freq == ICAL_WEEKLY_RECURRENCE) ||
                 (recur->freq == ICAL_MONTHLY_RECURRENCE))) {
                char freq[100]{};
                if (recur->freq == ICAL_DAILY_RECURRENCE) {
                    snprintf(freq, sizeof(freq), "Days %s %d\n", firstday, recur->interval);
                }
                if (recur->freq == ICAL_WEEKLY_RECURRENCE) {
                    int junk;
                    std::string wdays = get_weekdays(recur, junk);
                    // without BYDAY a weekly rule repeats on the weekday of DTSTART
                    if (wdays.empty()) wdays = weekday_of(dt);
                    if ((recur->interval > 1) && (wdays.find(' ') == std::string::npos)) {
                        // a single weekday every n weeks
                        snprintf(freq, sizeof(freq), "Days %s %d\n", firstday, 7 * recur->interval);
                    }
                    else if (recur->interval > 1) {
                        // several weekdays every n weeks cannot be represented
                        // by a single ical date set, since WeekDays has no
                        // interval.  Split it into one item per weekday, each
                        // repeating every 7*n days from its first occurrence.
                        // The weeks are counted from the week of DTSTART,
                        // with weeks starting on WKST (default monday).
                        int wkst = recur->week_start;
                        if ((wkst < 1) || (wkst > 7)) wkst = ICAL_MONDAY_WEEKDAY;
                        int dtwd = icaltime_day_of_week(dt);
                        for (size_t i = 0; i < wdays.length(); i += 2) {
                            int wd = wdays[i] - '0';
                            // days from DTSTART to this weekday in the same week
                            int offset = ((wd - wkst + 7) % 7) - ((dtwd - wkst + 7) % 7);
                            if (offset < 0) offset += 7 * recur->interval;
                            struct icaltimetype first = dt;
                            icaltime_adjust(&first, offset, 0, 0, 0);
                            char d[100];
                            snprintf(d, sizeof(d), "Days %d/%d/%d %d\n", first.day, first.month, first.year, 7 * recur->interval);
                            split_days.push_back(d);
                        }
                        snprintf(freq, sizeof(freq), "%s", split_days[0].c_str());
                    }
                    else {
                        snprintf(freq, sizeof(freq), "WeekDays %s Months 1 2 3 4 5 6 7 8 9 10 11 12\n", wdays.c_str());
                    }
                }
                if (recur->freq == ICAL_MONTHLY_RECURRENCE) {
                    if ((BY_LEN(recur, ICAL_BY_MONTH_DAY, by_month_day) > 0) &&
                        (BY_AT(recur, ICAL_BY_MONTH_DAY, by_month_day, 0) != 0)) {
                        // there may be multiple by_monthday entries, but we can
                        // only represent one
                        snprintf(freq, sizeof(freq), "Months %s %d\n", firstday, recur->interval);
                    }
                    if ((BY_LEN(recur, ICAL_BY_SET_POS, by_set_pos) > 0) &&
                        (BY_AT(recur, ICAL_BY_SET_POS, by_set_pos, 0) != 0)) {
                        // there may be multiple by_set_pos entries, but we can
                        // only represent one, and that must be positive
                        // first weekday of month
                        // ComplexMonths 1 1 1/10/2026 Forward ByWorkDay
                        // 6th weekday of month
                        // ComplexMonths 1 6 8/10/2026 Forward ByWorkDay
                        // 2nd thursday of month
                        // ComplexMonths 1 2 8/10/2026 Forward ByWeek 5
                        // 2nd thursday every 2 months
                        // ComplexMonths 2 2 8/10/2026 Forward ByWeek 5
                        // 4th-last thursday every 2 months
                        // ComplexMonths 2 4 8/10/2026 Backward ByWeek 5
                        int nth = BY_AT(recur, ICAL_BY_SET_POS, by_set_pos, 0);
                        const char* direction;
                        if (nth > 0) {
                            direction = "Forward";
                        } else {
                            direction = "Backward";
                            nth = 0 - nth;
                        }
                        int junk;
                        std::string wdays = get_weekdays(recur, junk);
                        if (wdays == "2 3 4 5 6") {
                            // working day m-f
                            snprintf(freq, sizeof(freq), "ComplexMonths %d %d %s %s ByWorkDay\n", recur->interval, nth, firstday, direction);
                        }
                        else if (wdays.length() == 1) {
                            // single day
                            snprintf(freq, sizeof(freq), "ComplexMonths %d %d %s %s ByWeek %s\n", recur->interval, nth, firstday, direction, wdays.c_str());
                        }
                    }
                    else if ((BY_LEN(recur, ICAL_BY_DAY, by_day) > 0) &&
                             !byday_has_ordinal(recur)) {
                        // BYDAY without an ordinal, e.g. BYDAY=TH or
                        // BYDAY=MO,WE: every such weekday of the month.
                        // Every n months is representable as a set of
                        // months when n divides 12.
                        // every thursday every 2 months from december
                        // WeekDays 5 Months 2 4 6 8 10 12
                        int junk;
                        std::string wdays = get_weekdays(recur, junk);
                        int interval = (recur->interval > 1) ? recur->interval : 1;
                        if (!wdays.empty() && ((12 % interval) == 0)) {
                            std::string months;
                            for (int k = 0; k < 12; k += interval) {
                                if (!months.empty()) months += " ";
                                months += std::to_string(((dt.month - 1 + k) % 12) + 1);
                            }
                            snprintf(freq, sizeof(freq), "WeekDays %s Months %s\n", wdays.c_str(), months.c_str());
                        }
                    }
                    else if ((BY_LEN(recur, ICAL_BY_DAY, by_day) > 0) &&
                             (BY_AT(recur, ICAL_BY_DAY, by_day, 0) != 0)) {
                        // BYDAY with an ordinal and no BYSETPOS, e.g.
                        // BYDAY=2TH or BYDAY=-1TH.  With BYSETPOS the
                        // ordinal comes from BYSETPOS (branch above).
                        // 2nd thursday every 2 months
                        // ComplexMonths 2 2 8/10/2026 Forward ByWeek 5
                        // last thursday every 2 months
                        // ComplexMonths 2 1 8/10/2026 Backward ByWeek 5
                        // The BYDAY value encodes both the weekday and the
                        // ordinal, so take the ordinal from get_weekdays().
                        int nth = 0;
                        std::string wdays = get_weekdays(recur, nth);
                        const char* direction;
                        if (nth > 0) {
                            direction = "Forward";
                        } else {
                            direction = "Backward";
                            nth = 0 - nth;
                        }
                        if ((nth > 0) && (wdays.length() == 1)) {
                            // single day
                            snprintf(freq, sizeof(freq), "ComplexMonths %d %d %s %s ByWeek %s\n", recur->interval, nth, firstday, direction, wdays.c_str());
                        }
                    }
                }
                if (strlen(freq) > 0) {
                    // have a known recurrence type
                    char start[20]{};
                    char finish[20]{};
                    snprintf(start, sizeof(start), "Start %s\n", firstday);
                    // local copy: with libical 4 the rule belongs to the property
                    struct icaltimetype until = recur->until;
                    if (icaltime_is_null_time(until) && (recur->count > 0))
                        until = count_to_until(recur, dt);
                    if (!icaltime_is_null_time(until)) {
                        snprintf(finish, sizeof(finish), "Finish %d/%d/%d\n", until.day, until.month, until.year);
                    }
                    std::string exclude = get_exdate(comp);
                    tail = std::string(start) + finish + exclude;
                    dates = std::string(freq) + tail;
                }
                else {
                    // unknown recurrence type
                    dates = "Single " + std::string(firstday) + "\n";
                }
            }
            else if (dt.is_date && (duration > 24*60)) {
                // all-day event spanning several days, no recurrence rule:
                // show it on every day from DTSTART up to (excluding) DTEND
                struct icaltimetype last = dt;
                icaltime_adjust(&last, (duration / (24*60)) - 1, 0, 0, 0);
                char finish[40];
                snprintf(finish, sizeof(finish), "Finish %d/%d/%d\n", last.day, last.month, last.year);
                dates = "Days " + std::string(firstday) + " 1\n" +
                        "Start " + std::string(firstday) + "\n" + finish;
            }
            else {
                // no recurrence rule
                dates = "Single " + std::string(firstday) + "\n";
            }
            dates += "End";
            if (split_days.empty()) split_days.push_back("");
          for (size_t part = 0; part < split_days.size(); part++) {
            // the first part keeps the uid, the others get "<uid>#<n>"
            std::string part_uid(uid);
            if (part > 0) {
                part_uid += "#" + std::to_string(part);
                dates = split_days[part] + tail + "End";
            }
            Item* item;
            // a DATE valued DTSTART is an all-day event, which ical
            // represents as a note rather than as an appointment
            if ((duration > 0) && !dt.is_date) {
                item = new Appointment;
                Appointment* itema = item->AsAppointment();
                item->SetUid(part_uid.c_str());
                item->SetLastModified(dtstamp);
                item->SetText(summary);
                itema->SetTimezone(tzid.c_str(), false);
                itema->SetStart(-1, atoi(start));
                itema->SetLength(atoi(length));
                output("\nAppt [\n");
                output("Uid", part_uid.c_str());
                output("LastModified", dtstamp);
                output("Contents", summary);
                output("Start", start);
                output("Length", length);
                output("Timezone", tzid.c_str());
                output("Dates", dates.c_str());
                set_dates(item, dates);
            } else {
                item = new Notice;
                item->SetUid(part_uid.c_str());
                item->SetLastModified(dtstamp);
                item->SetText(summary);
                output("\nNote [\n");
                output("Uid", part_uid.c_str());
                output("LastModified", dtstamp);
                output("Contents", summary);
                output("Dates", dates.c_str());
                set_dates(item, dates);
            }
            if (kind == ICAL_VTODO_COMPONENT) {
                item->SetTodo(1);
                output("Todo", "");
                if (status == ICAL_STATUS_COMPLETED) {
                    item->SetDone(1);
                    output("Done", "");
                }
            }
            calendar->Add(item);
            items[part_uid] = item;
            output("]\n");
          }
        }
        free(dtstamp);
        free(dtstart);
    }

    icalcomponent* child = icalcomponent_get_first_component(comp, ICAL_ANY_COMPONENT);
    while (child) {
        // Recursive call for depth-first traversal
        traverse_components(child, depth + 1);
        child = icalcomponent_get_next_component(comp, ICAL_ANY_COMPONENT);
    }
}

// "argv == <cmd> <cal>"
int Cmd_Import_ICS(ClientData, Tcl_Interp* tcl, int argc, const char* argv[]) {
    if (argc != 2) {
        TCL_Error(tcl, "illegal number of arguments");
    }

    Calendar_Tcl* cal = find_cal(tcl, argv[1]);
    if (cal == 0) {TCL_Error(tcl, "illegal calendar");}

    // create items map of uid -> item
    calendar = cal->main->GetCalendar();
    for (int i = 0; i < calendar->Size(); i++) {
        Item* item = calendar->Get(i);
        if (!item) continue;
        std::string uid = std::string(item->GetUid());
        if (items.find(uid) == items.end()) {
            // have not seen this uid, add it to the map
            items[uid] = item;
        }
    }

    char *line;
    icalcomponent *c;

    icalparser *parser = icalparser_new();
    icalparser_set_gen_data(parser, stdin);
    printf("%s", "Calendar [v3.0]");
    do {
        line = icalparser_get_line(parser, read_stream);
        c = icalparser_add_line(parser, line);
        if (c != 0) {
            traverse_components(c, 0);
            icalcomponent_free(c);
        }
    } while (line != 0);
    icalparser_free(parser);
    return 0;
}
