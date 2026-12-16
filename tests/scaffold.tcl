# Copyright (c) 1996  by Sanjay Ghemawat
proc start_test {category} {
    puts -nonewline stderr [format "%-20s" $category]
}

proc end_test {} {
    puts stderr ""
}

proc run {args} {
    puts -nonewline stderr .
    uplevel $args
}

# Like "run", but skip the test when running as root, for tests that
# depend on file permissions being enforced
proc run_unprivileged {args} {
    global test_skipped
    if {[exec id -u] == 0} {
        puts -nonewline stderr s
        incr test_skipped
        return
    }
    puts -nonewline stderr .
    uplevel $args
}

proc failed {msg} {
    global test_failures
    incr test_failures
    puts stderr "\n=== failure ==="
    puts stderr $msg
}

proc okay {script} {
    if {![catch {uplevel $script} msg]} {return}
    failed "error: $msg"
}

proc expect {script value} {
    if {[catch {uplevel $script} msg]} {
        failed $msg
        return
    }

    if {$msg ne $value} {
        failed "expected \"$value\", got \"$msg\""
    }
}

proc expect_error {script error} {
    if {![catch {uplevel $script} msg]} {
        failed $msg
        return
    }

    if {$msg ne $error} {
        failed "expected error \"$error\", got \"$msg\""
    }
}

proc init_tests {} {
    global testdir auto_path tmp ical test_failures test_skipped
    set test_failures 0
    set test_skipped 0

    set testdir $ical(library)/tests
    set auto_path [concat [list $testdir] $auto_path]
    set tmp icaltests

    catch {exec chmod -R u+w $tmp}
    catch {exec rm -rf $tmp}
    exec mkdir $tmp
}

proc cleanup_tests {} {
    set tmp icaltests
    catch {exec chmod -R u+w $tmp}
    catch {exec rm -rf $tmp}
}

# Clean up, report the number of failures and skipped tests, and exit
# with status 1 if any test failed
proc finish_tests {} {
    global test_failures test_skipped
    cleanup_tests
    if {$test_skipped > 0} {
        puts stderr "$test_skipped test(s) skipped (s): they need to run as a non-root user"
    }
    if {$test_failures > 0} {
        puts stderr "$test_failures test failure(s)"
        exit 1
    }
    exit 0
}
