/* Copyright (c) 1994 by Sanjay Ghemawat */
/*
 * Behaves like Tk main routine if display can be opened, otherwise
 * like the Tcl main routine.  The following control whether or not
 * Tk is used --
 *
 *      $DISPLAY in environment     Use Tk
 *      macOS                       Use Tk (Aqua Tk does not use $DISPLAY)
 *      -display                    Use Tk
 *      -list                       Do not use Tk
 *      -show                       Do not use Tk
 *      -print                      Do not use Tk
 *      -exportics                  Do not use Tk
 *      -addone                     Do not use Tk
 *      -addmultiple                Do not use Tk
 *      -nodisplay                  Do not use Tk
 *
 * The "-f <script>" (or "-file <script>") flag runs <script> instead of the
 * default ical startup, regardless of whether or not Tk is used.  The
 * script runs after the calendar commands and startup.tcl are loaded.
 * Without Tk, ical exits when the script finishes.  With Tk, ical then
 * runs the event loop until the script exits or all windows are closed,
 * like wish.
 *
 * All .tcl files from Tcl/Tk libraries are linked into the executable
 * as well to avoid depending on external files being installed correctly.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <tcl.h>
#include <tk.h>
#include "ical.h"

// Is Tk available?
static int have_tk;

// Was a script specified on the command line?
static int have_script;

// The script specified with "-f <script>"
static const char* script_file;

static int app_init(Tcl_Interp*);
static int Ical_Init(Tcl_Interp*);
static void print_error(Tcl_Interp*, int);

int
main(int argc, char* argv[]) {
    // XXX Hacky scanning of argument list to figure out whether
    // or not Tk is needed, and also if a script is specified on the
    // command line.

    have_script = 0;
#ifdef __APPLE__
    // The native macOS (Aqua) Tk draws on the window server and does not
    // use $DISPLAY, which is normally not set, so default to Tk there.
    // Use -nodisplay where no window server is available (e.g. over ssh).
    have_tk = 1;
#else
    have_tk = (getenv("DISPLAY") != 0);
#endif

    int i;
    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-display") == 0) {
            have_tk = 1;
            continue;
        }
        if (strcmp(argv[i], "-list") == 0) {
            have_tk = 0;
            continue;
        }
        if (strcmp(argv[i], "-show") == 0) {
            have_tk = 0;
            continue;
        }
        if (strcmp(argv[i], "-print") == 0) {
            have_tk = 0;
            continue;
        }
        if (strcmp(argv[i], "-exportics") == 0) {
            have_tk = 0;
            continue;
        }
        if (strcmp(argv[i], "-addone") == 0) {
            have_tk = 0;
            continue;
        }
        if (strcmp(argv[i], "-addmultiple") == 0) {
            have_tk = 0;
            continue;
        }
        if (strcmp(argv[i], "-nodisplay") == 0) {
            have_tk = 0;
            continue;
        }
        if ((strcmp(argv[i], "-f") == 0) || (strcmp(argv[i], "-file") == 0)) {
            // Does not decide whether Tk is used: the script may want it
            if (i+1 >= argc) {
                fprintf(stderr, "ical: %s requires a script file name\n", argv[i]);
                return 1;
            }
            have_script = 1;
            script_file = argv[++i];
            continue;
        }
    }

    // Strip out processed "-nodisplay" and "-f <script>" arguments.
    // Neither Tcl_Main nor Tk_Main understands "-f"; the script is run
    // by app_init.
    int j = 1;
    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-nodisplay") == 0) continue;
        if ((strcmp(argv[i], "-f") == 0) || (strcmp(argv[i], "-file") == 0)) {
            i++;
            continue;
        }
        argv[j++] = argv[i];
    }
    argv[j] = 0;
    argc = j;

    if (have_tk)
        Tk_Main(argc, argv, app_init);
    else
        Tcl_Main(argc, argv, app_init);

    return 0;
}

static int app_init(Tcl_Interp* tcl) {
    // If initialization fails (for example Tk cannot open the display,
    // or finds no usable font), report the error and exit.  Returning
    // TCL_ERROR would make Tcl_Main or Tk_Main print "application-specific
    // initialization failed" and then keep running instead of exiting.
    if ((Tcl_Init(tcl) != TCL_OK) ||
        (have_tk && (Tk_Init(tcl) != TCL_OK)) ||
        (Ical_Init(tcl) != TCL_OK)) {
        print_error(tcl, TCL_ERROR);
        Tcl_Exit(1);
    }

    if (have_script) {
        // Run the "-f" script.  Do not return to Tcl_Main or Tk_Main,
        // which would enter their interactive loop and read commands
        // from standard input.
        Tcl_SetVar2(tcl, "argv0", NULL, script_file, TCL_GLOBAL_ONLY);
        int code = Tcl_EvalFile(tcl, script_file);
        if (code != TCL_OK) {
            print_error(tcl, code);
            Tcl_Exit(1);
        }
        // Like wish, keep handling events until the script exits or
        // the windows are closed
        if (have_tk) Tk_MainLoop();
        Tcl_Exit(0);
    }

    // Perform default initialization
    if (have_tk) {
        if (Tcl_Eval(tcl, "ical_tk_script") == TCL_ERROR)
            return TCL_ERROR;

        // Do not bother returning to tkMain because it
        // will try to read from standard input.

        Tk_MainLoop();
        Tcl_Eval(tcl, "exit");
        exit(1);
    }

    // Default tcl code.  ical_no_tk_script exits on success.  Do not
    // return an error to Tcl_Main, because it would then fall into
    // its interactive loop and wait for commands on standard input.
    if (Tcl_Eval(tcl, "ical_no_tk_script") == TCL_ERROR) {
        // Tcl ignores SIGPIPE, so writing to a closed pipe (for
        // example "ical -show +30 | head") shows up as an EPIPE
        // error.  Exit quietly in that case, like other filters.
        const char* code = Tcl_GetVar2(tcl, "errorCode", NULL, TCL_GLOBAL_ONLY);
        if ((code == NULL) || (strncmp(code, "POSIX EPIPE", 11) != 0)) {
            print_error(tcl, TCL_ERROR);
        }
        Tcl_Exit(1);
    }
    Tcl_Exit(0);

    return TCL_OK;
}

// Print the error that was just returned with <code> to stderr, with its
// stack trace.  The trace is taken from the error's return options, not
// from the global errorInfo, which is not set by every error (for
// example when Tcl_EvalFile cannot open its file).
static void print_error(Tcl_Interp* tcl, int code) {
    Tcl_Obj* options = Tcl_GetReturnOptions(tcl, code);
    Tcl_IncrRefCount(options);
    Tcl_Obj* key = Tcl_NewStringObj("-errorinfo", -1);
    Tcl_IncrRefCount(key);
    Tcl_Obj* info = NULL;
    Tcl_DictObjGet(NULL, options, key, &info);
    fprintf(stderr, "%s\n", (info != NULL) ? Tcl_GetString(info) : Tcl_GetStringResult(tcl));
    Tcl_DecrRefCount(key);
    Tcl_DecrRefCount(options);
}

int Ical_Init(Tcl_Interp* tcl) {
    if (have_tk) {
        /* Load necessary Tk support code */
        Tk_MainWindow(tcl);
    }

    // Non-Tk ical commands
    Tcl_CreateCommand(tcl, "calendar",     Cmd_CreateCalendar,  NULL, NULL);
    Tcl_CreateCommand(tcl, "notice",       Cmd_CreateNotice,    NULL, NULL);
    Tcl_CreateCommand(tcl, "appointment",  Cmd_CreateAppt,      NULL, NULL);
    Tcl_CreateCommand(tcl, "date",         Cmd_Date,            NULL, NULL);
    Tcl_CreateCommand(tcl, "ical_time",    Cmd_Time,            NULL, NULL);
    Tcl_CreateCommand(tcl, "de_monthdays", Cmd_MonthDays,       NULL, NULL);
    Tcl_CreateCommand(tcl, "hilite_loop",  Cmd_HiliteLoop,      NULL, NULL);
    Tcl_CreateCommand(tcl, "import_ics",   Cmd_Import_ICS,      NULL, NULL);
    Tcl_CreateCommand(tcl, "ical_expand_file_name", Cmd_ExpandFileName, 0, 0);

    // Initialize ical stuff.  $ICAL_LIBRARY overrides the installed
    // library directory, for example to run the test suite against a
    // staged install ("make check") before ical is installed.
    const char* libdir = getenv("ICAL_LIBRARY");
    if ((libdir == NULL) || (libdir[0] == '\0')) libdir = ICALLIBDIR;
    std::string startup = std::string(libdir) + "/startup.tcl";
    if (Tcl_EvalFile(tcl, startup.c_str()) != TCL_OK)
        return TCL_ERROR;

    if (Tcl_Eval(tcl, "ical_init") == TCL_ERROR)
        return TCL_ERROR;

    return TCL_OK;
}

