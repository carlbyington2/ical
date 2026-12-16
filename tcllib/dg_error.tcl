# Copyright (c) 1993 by Sanjay Ghemawat
#############################################################################
# Error Dialog
#
# Commands
#
#       error_notify <leader> <message> [<title>]
#               Display error message to user.

proc error_notify {leader message {title Error}} {
    if {[info commands tk] eq ""} {
        # Tk is not available
        puts stderr $message
        return
    }

    set icon [expr {($title eq "Info") ? "info" : "warning"}]
    tk_messageBox -parent [dialog_parent $leader] -title $title\
        -icon $icon -type ok -message $message
    return
}
