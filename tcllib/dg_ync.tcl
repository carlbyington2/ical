# Copyright (c) 1993 by Sanjay Ghemawat
#############################################################################
# Yes/No/Cancel Dialog
#
# Commands
#
#       yes_no_cancel <leader> <message> <yes-text>? <no-text>? <cancel-text>?
#               Confirm with user.  Returns "yes", "no" or "cancel".
#
# This uses the standard Tk message box, which has fixed Yes, No and
# Cancel buttons.  The label arguments are kept for compatibility and
# are ignored, so the message has to make the meaning of the buttons clear.

proc yes_no_cancel {leader message {y Yes} {n No} {c Cancel}} {
    return [tk_messageBox -parent [dialog_parent $leader] -title Confirm\
                -icon question -type yesnocancel -message $message]
}
