ACLOCAL_AMFLAGS = -I m4

bin_PROGRAMS = ical
bin_SCRIPTS  = ical2pdf
icallibdir = $(pkglibdir)/v@ICAL_RPMVERSION@
nobase_dist_icallib_DATA = @ICAL_SCRIPTS@ $(srcdir)/tclIndex \
	       @ICAL_TCLLIB_SCRIPTS@ $(srcdir)/tcllib/tclIndex \
	       @ICAL_CONTRIB@ @ICAL_IMAGES@
icallib_DATA = $(builddir)/startup.tcl

docdir = $(prefix)/share/doc/@PACKAGE_NAME@
doc_DATA = @ICAL_DOC@

EXTRA_DIST = ical2pdf startup.tcl.in COPYRIGHT.ORIG Makefile.am developer.tools tests
dist_man1_MANS = doc/ical.man

appdir = $(prefix)/share/applications
app_DATA = ical.desktop

metadir = $(prefix)/share/metainfo
meta_DATA = com.five-ten-sg.ical.metainfo.xml

icondir = $(prefix)/share/icons/hicolor/scalable/apps
icon_DATA = @ICAL_ICON@

licensedir = $(prefix)/share/licenses/ical
license_DATA = @ICAL_LICENSE@

ical_SOURCES = cal_tcl.cpp dateeditor.cpp dispatch.cpp ical.cpp ical2.cpp ical_tcl.cpp \
	       item_tcl.cpp object.cpp time_tcl.cpp main.cpp
ical_CPPFLAGS = -DICALLIBDIR='"$(icallibdir)"' -I$(srcdir)/calendar -I$(srcdir)/types -I$(srcdir)/time @TK_XINCLUDES@
ical_LDADD = libcalendar.a libtime.a libtypes.a -lical -licui18n -licuuc \
	     @TK_LIB_SPEC@ @TCL_LIB_SPEC@ @TK_LIBS@

noinst_LIBRARIES = libcalendar.a libtime.a libtypes.a

libcalendar_a_CPPFLAGS = -I$(srcdir)/types -I$(srcdir)/time
libcalendar_a_SOURCES = calendar/arrays.cpp calendar/calendar.cpp \
			calendar/calfile.cpp calendar/dateset.cpp \
			calendar/item.cpp calendar/lexer.cpp calendar/misc.cpp \
			calendar/options.cpp calendar/smallintset.cpp \
			calendar/uid.cpp

libtime_a_SOURCES = time/Date.cpp time/Month.cpp time/Time.cpp time/WeekDay.cpp \
		    time/Year.cpp time/parse.cpp

libtypes_a_SOURCES = types/bitvec.cpp types/hashfuncs.cpp types/intset.cpp

CLEANFILES = $(icallib_DATA) $(app_DATA)

# cannot do it in configure, as libdir is not known there :(
startup.tcl: startup.tcl.in
	@SED@ -e 's!@''PACKAGE_VERSION''@!@ICAL_RPMVERSION@!g' \
	      -e 's!@''MAILER''@!@MAILER@!g' \
	      -e 's!@''pkgdocdir''@!$(pkgdocdir)!g' \
	      -e 's!@''pkglibdir''@!$(pkglibdir)!g' \
	      -e 's!@''icallibdir''@!$(icallibdir)!g' < $< > $@

noinst_HEADERS = cal_tcl.h calendar/arrays.h calendar/calendar.h \
		 calendar/calfile.h calendar/dateset.h \
		 calendar/item.h calendar/itemmap.h calendar/lexer.h \
		 calendar/misc.h calendar/options.h calendar/smallintset.h \
		 calendar/statfix.h calendar/uid.h calendar/version.h \
		 collect.h config.h dateeditor.h dispatch.h ical.h item_tcl.h object.h \
		 types/Array.h types/basic.h time/Date.h time/Month.h \
		 time/Time_.h time/WeekDay.h time/Year.h time/parse.h \
		 types/Array.h types/basic.h types/bitvec.h types/hashfuncs.h \
		 types/htable.h types/htable_p.h types/intset.h \
		 types/ohashmap.h types/ohashset.h types/tablerep.h

# "make check": install into a staging directory, add the test suite, and
# run it there with ICAL_LIBRARY pointing at the staged library and HOME
# at a scratch directory.  The dialog tests (tests/x.tcl) need an X
# display and are only run when DISPLAY is set, e.g. under xvfb-run.
CHECK_ROOT = $(abs_builddir)/check-root
CHECK_LIB  = $(CHECK_ROOT)$(icallibdir)

check-local: all
	rm -rf $(CHECK_ROOT)
	$(MAKE) $(AM_MAKEFLAGS) install DESTDIR=$(CHECK_ROOT)
	cp -R $(srcdir)/tests $(CHECK_LIB)/
	mkdir -p $(CHECK_ROOT)/home $(CHECK_ROOT)/run
	cd $(CHECK_ROOT)/run && HOME=$(CHECK_ROOT)/home ICAL_LIBRARY=$(CHECK_LIB) \
	    $(abs_builddir)/ical$(EXEEXT) -nodisplay -f $(CHECK_LIB)/tests/no_x.tcl </dev/null
	if test -n "$$DISPLAY"; then \
	    cd $(CHECK_ROOT)/run && HOME=$(CHECK_ROOT)/home ICAL_LIBRARY=$(CHECK_LIB) \
	        $(abs_builddir)/ical$(EXEEXT) -f $(CHECK_LIB)/tests/x.tcl </dev/null; \
	else \
	    echo "DISPLAY is not set: skipping the dialog tests (tests/x.tcl)"; \
	fi
	rm -rf $(CHECK_ROOT)

clean-local:
	rm -rf $(CHECK_ROOT)
