
sub logTestResult {
    my ($result, $message) = @_;
    if ($result) {
        print "$ts [PASS] $message\n";
        print $logfh "$ts [PASS] $message\n";
        $passed++;
    } else {
        print "$ts [FAIL] $message\n";
        print $logfh "$ts [FAIL] $message\n";
        $failed++;
    }
    print "\n";
}


given ($type) {

    when ("contains") {
        $total++;
        my $text = $args[0];
        logTestResult(($response =~ /\Q$text\E/), "contains '$text'");
    }

    when ("capture") {
        $total++;
        my $regex = $args[0];
        if ($response =~ /$regex/) {
            logTestResult(1, "captured: $1");
        } else {
            logTestResult(0, "could not capture using '$regex'");
        }
    }

    when (/^(\w+)\(\)$/) {
        my $subroutine = $1;
        my ($expected) = @args;
        $total++;
        if (TestValidations->can($subroutine)) {
            no warnings 'once';
            $TestValidations::ts = $ts;
            $TestValidations::logfh = $logfh;
            my $result = TestValidations->$subroutine($response_oneline, $expected);
            logTestResult($result, "$subroutine() validation " . ($result ? "passed" : "failed. Expected: '$expected'"));
        } else {
            logTestResult(0, "Unknown validation subroutine '$subroutine()'");
        }
    }

    when ("read_pin") {
        $total++;
        my ($pin, $expected_value, $expected_dir) = @args;
        my $pattern = qr/(Input|Output)\s+Pin\s+$pin\s+slot\s+\d+\s+\(.*?\)\s+=\s+(\d)/i;
        if ($response =~ /$pattern/) {
            my ($direction, $value) = ($1, $2);
            my $pass = 1;
            my @messages;
            if (lc($direction) ne lc($expected_dir)) {
                push @messages, "direction mismatch: expected $expected_dir, got $direction";
                $pass = 0;
            }
            if ($value ne $expected_value) {
                push @messages, "read pin $pin = $value (expected $expected_value)";
                $pass = 0;
            }
            if ($pass) {
                logTestResult(1, "read pin $pin = $expected_value [$expected_dir]");
            } else {
                logTestResult(0, join("; ", @messages));
            }
        } else {
            logTestResult(0, "could not find read value for pin $pin");
        }
    }

    when ("write_pin") {
        $total++;
        my ($pin, $value) = @args;
        my $pattern = qr/Wrote\s+$value\s+to\s+pin\s+#\s+$pin\s+slot\s+\d+\s+\(.*?\)/i;
        if ($response =~ /$pattern/) {
            if ($response =~ /Output\s+Pin\s+$pin\b/i) {
                logTestResult(1, "write pin $pin $value confirmed (Output)");
            } else {
                logTestResult(0, "write pin $pin $value confirmed, but no Output pin found");
            }
        } else {
            logTestResult(0, "write pin $pin $value not confirmed");
        }
    }

    default {
        logTestResult(0, "Unknown test type '$type' on line $line");
    }
}
