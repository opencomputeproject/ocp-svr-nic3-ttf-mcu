#!/usr/bin/perl
use strict;
use warnings;
use Device::SerialPort;
use Time::HiRes qw(usleep);
use Data::Dumper;

# --- Helper: Timestamp ---
sub timestamp {
    my @t = localtime();
    return sprintf("%04d-%02d-%02d %02d:%02d:%02d",
        $t[5]+1900, $t[4]+1, $t[3], $t[2], $t[1], $t[0]);
}

my $total = 0;
my $passed = 0;
my $failed = 0;

# ----- CONFIG -----
my $port_name = "/dev/tty.usbmodem1443201";
my $baud = 115200;
my $test_file = "dual_boards.test";
my $response_timeout = 5;   # seconds
my $boot_read_iterations = 15;

(my $logfile = $test_file) =~ s/\.test$/.out/;
# ------------------

# --- Setup serial port ---
my $port = Device::SerialPort->new($port_name) or die "Cannot open $port_name\n";
$port->baudrate($baud);
$port->databits(8);
$port->parity("none");
$port->stopbits(1);
$port->read_char_time(0);
$port->read_const_time(2000); # 2 second read timeout

# --- Open log file ---
open my $logfh, '>', $logfile or die "Cannot open log file $logfile\n";

# --- Parse .test file into linear test cases ---
open my $fh, '<', $test_file or die "Cannot open $test_file\n";

my @test_cases;

while (<$fh>) {
    chomp;
    next if /^\s*$/ || /^\s*#/;

    my ($cmd, $type, @args) = split /\s*\|\s*/;
    my $line_number = $.;

    push @test_cases, {
        cmd => $cmd,
        type => $type,
        args => \@args,
        line => $line_number
    };
}
close $fh;

$port->lookclear();

# --- Boot output capture ---
print "=== Capturing boot output ===\n";
print $logfh "=== Capturing boot output ===\n";

my $boot_log = '';
for (1..$boot_read_iterations) {
    my ($count, $chunk) = $port->read(512);
    last unless $count;
    $boot_log .= $chunk;
    sleep(0.2);
}

print "Boot output:\n$boot_log\n";
print $logfh "Boot output:\n$boot_log\n\n";

if ($boot_log =~ /(ERROR|FAIL)/i) {
    print "[WARNING] Boot output contains potential error(s)!\n";
    print $logfh "[WARNING] Boot output contains potential error(s)!\n";
}

print "=== Starting test cases ===\n\n";
print $logfh "=== Starting test cases ===\n\n";

# --- Run each test case line by line ---
foreach my $test (@test_cases) {

    my $cmd = $test->{cmd};
    my $type = $test->{type};
    my @args = @{ $test->{args} };
    my $line = $test->{line};
    my $ts = timestamp();

    my $response = '';

    # --- If sleep, handle directly ---
	if ($cmd eq 'sleep') {

		my $duration_ms = $args[0] || 0;
		my $comment = $args[1] || '';

		print "[INFO] Sleeping for $duration_ms ms. $comment\n";
		print $logfh "[INFO] Sleeping for $duration_ms ms. $comment\n";
		usleep($duration_ms * 1000);

		$total++;
		$passed++;

		print "\n";
		print $logfh "\n";
		next;
	}

	my $cmd_args = $cmd; # join(' ', $cmd, @args);
	print "$ts [SENT] $line '$cmd_args'\n";
	print $logfh "$ts [SENT] $line '$cmd_args'\n";
	
    # --- Send command ---
    $port->write("$cmd\r\n");
    usleep(100_000);  # 100ms delay

    # --- Read response ---
    my $start_time = time();

    while (time() - $start_time < $response_timeout) {
        my ($count, $chunk) = $port->read(512);
        if ($count) {
            $response .= $chunk;
            if ($chunk =~ /Scan complete|pins complete|> $/) {
                last;
            }
        } else {
            usleep(200_000);  # 200ms pause
        }
    }

    $response ||= '';

	my $ts2 = timestamp();

	# Remove echoed command (first line matching the command itself)
#	$response =~ s/^[\r\n]*\Q$cmd\E\s*[\r\n]+//mi;
#	$response =~ s/^(?:.*?>\s*)?\Q$cmd\E\s*[\r\n]+//mig;
#	my $prefix = substr($cmd, 0, 3);
#	$response =~ s/^(?:.*?>\s*)?\Q$prefix\E.*[\r\n]+//mig;
	# Remove the first line — assumed to be the (possibly garbled) echoed command
	$response =~ s/^[^\r\n]*[\r\n]+//;

	# Remove prompt lines eg dsff[1]> or dsff[2]>
	$response =~ s/^dsff\[\d+\]>\s*//mg;

	# Sanitize response for one-line logging
	(my $response_oneline = $response) =~ s/[\r\n]+/ /g;
	$response_oneline =~ s/\s+/ /g;  # Collapse multiple spaces

	my $ts_resp = timestamp();
	print "$ts_resp [RECV] $response_oneline\n";
	print $logfh "$ts_resp [RECV] $response_oneline\n";


    # --- Find I2C addresses for this response ---
    my @found_i2c = ($response =~ /Found device at address (\d+)/g);
    my %found_i2c_map = map { $_ => 1 } @found_i2c;

    ### --- Evaluate the test type ---

    if ($type eq 'contains') {
        $total++;
        my $text = $args[0];
        if ($response =~ /\Q$text\E/) {
            print "$ts2 [PASS] contains '$text'\n";
            print $logfh "[PASS] contains '$text'\n";
            $passed++;
        } else {
            print "$ts2 [FAIL] missing '$text'\n";
            print $logfh "$ts2 [FAIL] missing '$text'\n";
            $failed++;
        }
    }
    elsif ($type eq 'capture') {
        $total++;
        my $regex = $args[0];
        if ($response =~ /$regex/) {
            print "$ts2 [PASS] captured: $1\n";
            print $logfh "$ts2 [PASS] captured: $1\n";
            $passed++;
        } else {
            print "$ts2 [FAIL] could not capture using '$regex'\n";
            print $logfh "$ts2 [FAIL] could not capture using '$regex'\n";
            $failed++;
        }
    }
    elsif ($type eq 'validate_i2c') {
        $total++;
        my $expected = $args[0];
        if ($found_i2c_map{$expected}) {
            print "$ts2 [PASS] found I2C address $expected\n";
            print $logfh "$ts2 [PASS] found I2C address $expected\n";
            $passed++;
        } else {
            my $found_list = join(", ", sort keys %found_i2c_map) || "none";
            print "$ts2 [FAIL] I2C address $expected not found. Found addresses: $found_list\n";
            print $logfh "$ts2 [FAIL] I2C address $expected not found. Found addresses: $found_list\n";
            $failed++;
        }
    }
    elsif ($type eq 'validate_i2c_count') {
        $total++;
        my $expected = $args[0];
        my $found = scalar @found_i2c;
        if ($found >= $expected) {
            print "$ts2 [PASS] found $found I2C devices (minimum expected $expected)\n";
            print $logfh "$ts2 [PASS] found $found I2C devices (minimum expected $expected)\n";
            $passed++;
        } else {
            my $found_list = join(", ", sort keys %found_i2c_map) || "none";
            print "$ts2 [FAIL] only $found I2C devices found, expected at least $expected. Found addresses: $found_list\n";
            print $logfh "$ts2 [FAIL] only $found I2C devices found, expected at least $expected. Found addresses: $found_list\n";
            $failed++;
        }
    }
    elsif ($type eq 'read_pin') {
        $total++;
        my ($pin, $expected_value, $expected_dir) = @args;
        my $pattern = qr/(Input|Output)\s+Pin\s+$pin\s+slot\s+\d+\s+\(.*?\)\s+=\s+(\d)/i;
        if ($response =~ /$pattern/) {
            my ($direction, $value) = ($1, $2);
            my $pass = 1;

            if (lc($direction) ne lc($expected_dir)) {
                print "$ts2 [FAIL] pin $pin direction mismatch: expected $expected_dir, got $direction\n";
                print $logfh "$ts2 [FAIL] pin $pin direction mismatch: expected $expected_dir, got $direction\n";
                $pass = 0;
            }
            if ($value ne $expected_value) {
                print "$ts2 [FAIL] read pin $pin = $value (expected $expected_value)\n";
                print $logfh "$ts2 [FAIL] read pin $pin = $value (expected $expected_value)\n";
                $pass = 0;
            }

            if ($pass) {
                print "$ts2 [PASS] read pin $pin = $expected_value [$expected_dir]\n";
                print $logfh "$ts2 [PASS] read pin $pin = $expected_value [$expected_dir]\n";
                $passed++;
            } else {
                $failed++;
            }
        } else {
            print "$ts2 [FAIL] could not find read value for pin $pin\n";
            print $logfh "$ts2 [FAIL] could not find read value for pin $pin\n";
            $failed++;
        }
    }
    elsif ($type eq 'write_pin') {
        $total++;
        my ($pin, $value) = @args;
        my $pattern = qr/Wrote\s+$value\s+to\s+pin\s+#\s+$pin\s+slot\s+\d+\s+\(.*?\)/i;
        if ($response =~ /$pattern/) {
            if ($response =~ /Output\s+Pin\s+$pin\b/i) {
                print "$ts2 [PASS] write pin $pin $value confirmed (Output)\n";
                print $logfh "$ts2 [PASS] write pin $pin $value confirmed (Output)\n";
                $passed++;
            } else {
                print "$ts2 [FAIL] write pin $pin $value confirmed, but no Output pin found\n";
                print $logfh "$ts2 [FAIL] write pin $pin $value confirmed, but no Output pin found\n";
                $failed++;
            }
        } else {
            print "$ts2 [FAIL] write pin $pin $value not confirmed\n";
            print $logfh "$ts2 [FAIL] write pin $pin $value not confirmed\n";
            $failed++;
        }
    }
    else {
        print "$ts2 [WARN] Unknown test type '$type' on line $line\n";
        print $logfh "$ts2 [WARN] Unknown test type '$type' on line $line\n";
    }

    print "\n";
    print $logfh "\n";
}

$port->close;

print "\n=== TEST SUMMARY ===\n";
print "Total tests: $total\n";
print "Passed:      $passed\n";
print "Failed:      $failed\n";

print $logfh "\n=== TEST SUMMARY ===\n";
print $logfh "Total tests: $total\n";
print $logfh "Passed:      $passed\n";
print $logfh "Failed:      $failed\n";

if ($failed > 0) {
    print "Overall result: FAIL\n";
    print $logfh "Overall result: FAIL\n";
} else {
    print "Overall result: PASS\n";
    print $logfh "Overall result: PASS\n";
}

close $logfh;
