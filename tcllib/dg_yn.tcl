# Copyright (c) 1993 by Sanjay Ghemawat
#############################################################################
# Yes/No Dialog
#
# Commands
#
#       yes_or_no <leader> <message> <yes-text>? <no-text>?
#               Confirm with user.  Returns 1 for yes, 0 for no.
#
# This uses the standard Tk message box, which has fixed button labels.
# The <yes-text> and <no-text> arguments are kept for compatibility: a
# "Yes"/"No" pair asks Yes/No, anything else asks OK/Cancel.

proc yes_or_no {leader message {y Okay} {n Cancel}} {
    if {($y eq "Yes") || ($n eq "No")} {
        set type yesno
    } else {
        set type okcancel
    }
    set answer [tk_messageBox -parent [dialog_parent $leader] -title Confirm\
                    -icon question -type $type -message $message]
    return [expr {($answer eq "ok") || ($answer eq "yes")}]
}
