# Copyright (c) 1996  by Sanjay Ghemawat
# Dialog tests

proc dialog_tests {} {
    start_test "Dialogs"

    run dg_bug

    # Test dialogs with and without a leader window
    global leader

    set leader ""
    run dg_error
    run dg_file
    run dg_num
    run dg_string
    run dg_yn
    run dg_ync

    set leader .foobar
    toplevel .foobar
    pack [canvas .foobar.c -width 8i -height 8i]
    update

    run dg_error
    run dg_file
    run dg_num
    run dg_string
    run dg_yn
    run dg_ync

    destroy .foobar

    end_test
}

proc dg_bug {} {
    after 500 {set bug(done) cancel}
    expect {bug_notify cat foo "Test message"} {}
}

# The standard Tk dialogs are driven by pressing their buttons.  On X11
# the message box is <parent>.__tk__messagebox with a button named after
# each answer, and the file dialog is <parent>.__tk_filedialog.
proc press_later {kind button} {
    after 500 [list press_now $kind $button]
}

proc press_now {kind button} {
    global leader
    set p [dialog_parent $leader]
    if {$p eq "."} {set p ""}
    set w $p.$kind
    if {$kind eq "__tk_filedialog"} {
        set b $w.contents.f2.$button
    } else {
        set b $w.$button
    }
    if {[winfo exists $b] && [winfo ismapped $w]} {
        $b invoke
    } else {
        after 100 [list press_now $kind $button]
    }
}

proc dg_error {} {
    global leader
    press_later __tk__messagebox ok
    expect {error_notify $leader {This is a test} "Error Test"} {}
}

proc dg_file {} {
    global leader
    set f /tmp/ical_dg_test.cal
    close [open $f w]

    press_later __tk_filedialog cancel
    expect {get_file_name $leader "Test" "Testing file selector" fname $f} 0

    press_later __tk_filedialog ok
    expect {get_file_name $leader "Test" "Testing file selector" fname $f} 1
    expect {set fname} $f

    set n /tmp/ical_dg_new.txt
    file delete $n
    press_later __tk_filedialog ok
    expect {get_file_name $leader "Test" "Testing save selector" fname $n save} 1
    expect {set fname} $n

    file delete $f
}

proc dg_num {} {
    global leader
    after 500 {set num_done 0}
    expect {get_number $leader "Test" "Testing number selector" X 0 100 10 50 result} 0

    after 500 {set num_done 1}
    expect {get_number $leader "Test" "Testing number selector" X 0 100 10 50 result} 1
    expect {set result} 50
}

proc dg_string {} {
    global leader
    after 500 {set str_done 0}
    expect {get_string $leader "Test" "Testing string entry" Foobar result} 0

    after 500 {set str_done 1}
    expect {get_string $leader "Test" "Testing string entry" Foobar result} 1
    expect {set result} Foobar
}

proc dg_yn {} {
    global leader
    press_later __tk__messagebox cancel
    expect {yes_or_no $leader "Testing yes/no dialog"} 0

    press_later __tk__messagebox ok
    expect {yes_or_no $leader "Testing yes/no dialog"} 1

    press_later __tk__messagebox no
    expect {yes_or_no $leader "Testing yes/no dialog" Yes No} 0

    press_later __tk__messagebox yes
    expect {yes_or_no $leader "Testing yes/no dialog" Yes No} 1
}

proc dg_ync {} {
    global leader
    press_later __tk__messagebox cancel
    expect {yes_no_cancel $leader "Testing yes/no/cancel dialog"} cancel

    press_later __tk__messagebox no
    expect {yes_no_cancel $leader "Testing yes/no/cancel dialog"} no

    press_later __tk__messagebox yes
    expect {yes_no_cancel $leader "Testing yes/no/cancel dialog"} yes
}
