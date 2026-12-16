/* Copyright (c) 1993 by Sanjay Ghemawat */
#include "basic.h"
#include "cal_tcl.h"
#include "ical.h"
#include "item_tcl.h"

/*
 * Notice Creator
 *
 *      notice <name>
 */

int Cmd_CreateNotice(ClientData, Tcl_Interp* tcl, int argc, const char* argv[]) {
    if (argc != 1) {
        TCL_Error(tcl, "invalid arguments to notice");
    }

    Item_Tcl* item = new Item_Tcl(tcl, new Notice, 0);
    TCL_Return(tcl, (char*) item->handle());
}

/*
 * Appointment Creator
 *
 *      appointment <name>      -- Returns <name>
 */

int Cmd_CreateAppt(ClientData, Tcl_Interp* tcl, int argc, const char* argv[]) {
    if (argc != 1) {
        TCL_Error(tcl, "invalid arguments to appointment");
    }

    Item_Tcl* item = new Item_Tcl(tcl, new Appointment, 0);
    TCL_Return(tcl, (char*) item->handle());
}

/*
 * Calendar Creator
 *
 *      calendar <name> <filename>      -- Returns <name>
 */

int Cmd_CreateCalendar(ClientData, Tcl_Interp* tcl, int argc, const char* argv[]) {
    if (argc != 3) {
        TCL_Error(tcl, "invalid arguments to calendar");
    }

    Calendar_Tcl* c = new Calendar_Tcl(tcl, argv[1], argv[2]);
    if (!c->error())
        TCL_Return(tcl, "");

    Tcl_SetResult(tcl, (char*)c->error_msg(), TCL_VOLATILE);
    delete c;
    return TCL_ERROR;
}

/*
 * usage        ical_expand_file_name <filename>
 * effects      Converts <filename> into a name suitable for passing
 *              to the local operating system, expanding a leading
 *              "~" or "~user".  If any part of the translation fails,
 *              this routine returns an error.  Otherwise it returns
 *              the translated file name.
 */
int Cmd_ExpandFileName(ClientData, Tcl_Interp* tcl, int argc, const char* argv[]) {
    if (argc != 2) {
        TCL_Error(tcl, "invalid arguments to expand_file_name");
    }

    // Tcl 9 no longer performs tilde expansion in Tcl_TranslateFileName
    // or in any other file name handling, so do it explicitly with
    // "file tildeexpand".  (Tcl_FSTildeExpand would avoid the command
    // evaluation, but it only exists in Tcl 9.0.1 and later.)
    const char* name = argv[1];
    Tcl_Obj* expanded = NULL;
    if (name[0] == '~') {
        Tcl_Obj* cmd[3];
        cmd[0] = Tcl_NewStringObj("file", -1);
        cmd[1] = Tcl_NewStringObj("tildeexpand", -1);
        cmd[2] = Tcl_NewStringObj(name, -1);
        for (int i = 0; i < 3; i++) Tcl_IncrRefCount(cmd[i]);
        int code = Tcl_EvalObjv(tcl, 3, cmd, TCL_EVAL_GLOBAL);
        for (int i = 0; i < 3; i++) Tcl_DecrRefCount(cmd[i]);
        if (code != TCL_OK) return TCL_ERROR;
        expanded = Tcl_GetObjResult(tcl);
        Tcl_IncrRefCount(expanded);
        name = Tcl_GetString(expanded);
    }

    Tcl_DString buf;
    char* result = Tcl_TranslateFileName(tcl, name, &buf);
    if (result != NULL) {
        Tcl_SetResult(tcl, result, TCL_VOLATILE);
        Tcl_DStringFree(&buf);
    }
    if (expanded != NULL) Tcl_DecrRefCount(expanded);
    return (result != NULL) ? TCL_OK : TCL_ERROR;
}
