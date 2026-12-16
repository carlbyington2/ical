# Copyright (c) 1993 by Sanjay Ghemawat
#############################################################################
# File Dialog
#
# Commands
#
#       get_file_name <leader> <title> <message> <var> [<init>] [<mode>]
#               Get file name from user.  The name is stored in <var>.
#               Returns true iff user does not cancel operation.
#               <init> is an initial directory or file name.  <mode>
#               is "open" (default) to select an existing file, or
#               "save" to select a file to write.  The standard Tk file
#               dialog has no room for <message>; it is ignored.

proc get_file_name {leader title message var {init {}} {mode open}} {
    set opts [list -parent [dialog_parent $leader] -title $title]
    if {$init ne {}} {
        catch {set init [file tildeexpand $init]}
        if {[file isdirectory $init]} {
            lappend opts -initialdir $init
        } else {
            lappend opts -initialdir [file dirname $init] -initialfile [file tail $init]
        }
    }

    if {$mode eq "save"} {
        set name [tk_getSaveFile {*}$opts]
    } else {
        set name [tk_getOpenFile {*}$opts]
    }
    if {$name eq ""} {return 0}

    upvar $var returnVar
    set returnVar $name
    return 1
}
