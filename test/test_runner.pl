#!/usr/bin/perl
use strict;
use warnings;
use Device::SerialPort;
use Time::HiRes qw(usleep);
use Data::Dumper;
use FindBin;
use lib $FindBin::Bin;   # Add current directory to module search path
require "test_validations.pl";

# --- Helper: Timestamp ---
sub timestamp {
    my @t = localtime();
    return sprintf("%04d-%02d-%02d %02d:%02d:%02d",
        $t[5]+1900, $t[4]+1, $t[3], $t[2], $t[1], $t[0]);
}

my $total = 0;
my $passed = 0;
my $failed = 0;
my $last_cmd = undef;
my $continuation = 0;
my $response_oneline;
my $response;
our $ts;

# ----- CONFIG -----
my $port_name = "/dev/tty.usbmodem1443201";
my $baud = 115200;
my $test_file = "dual_boards.test";
my $response_timeout = 5;   # seconds
my $boot_read_iterations = 15;
(my $logfile = $test_file) =~ s/\.test$/.out/;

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

# print Dumper \@test_cases;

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
foreach my $test (@test_cases) 
{
	# extract the test case parameters from the hash
    my $cmd = $test->{cmd};
    my $type = $test->{type};
    my @args = @{ $test->{args} };
    my $line = $test->{line};

    $ts = timestamp();

	if ($cmd eq 'sleep') 
	{
    	# --- If sleep, handle directly (no send to board) ---
		my $duration_ms = $args[0] || 0;
		my $comment = $args[1] || '';

		print "$ts [INFO] Sleeping for $duration_ms ms. $comment\n";
		print $logfh "$ts [INFO] Sleeping for $duration_ms ms. $comment\n";
		usleep($duration_ms * 1000);

		$total++;
		$passed++;

		print "\n";
		print $logfh "\n";
		next;
	}

	# '+' in column 1 means to continue validation using the previous command and response
	if ($cmd =~ /^\s*\+\s*$/) 
	{
		$cmd = $last_cmd;   		# keep using previous command
		$continuation = 1;          # don't continuation
		print "$ts [CONT] $line '$cmd' $type args: @args\n";
		print $logfh "$ts [CONT] $line $type '$cmd' args: @args\\n";
	} 
	else 
	{
		$last_cmd = $cmd;
		$continuation = 0;

		# send the command
		$port->write("$cmd\r\n");
		usleep(100_000);  # 100ms delay
		print "$ts [SENT] $line '$cmd'\n";
		print $logfh "$ts [SENT] $line '$cmd'\n";

		# --- Read response ---
		my $start_time = time();
		$response = '';

		while (time() - $start_time < $response_timeout) 
		{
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
		($response_oneline = $response) =~ s/[\r\n]+/ /g;
		$response_oneline =~ s/\s+/ /g;  # Collapse multiple spaces

		my $ts_resp = timestamp();
		print "$ts_resp [RECV] $response_oneline\n";
		print $logfh "$ts_resp [RECV] $response_oneline\n";
	}

    ### --- Evaluate the test type ---

    if ($type eq 'contains') {
        $total++;
        my $text = $args[0];
        if ($response =~ /\Q$text\E/) {
            print "$ts [PASS] contains '$text'\n";
            print $logfh "[PASS] contains '$text'\n";
            $passed++;
        } else {
            print "$ts [FAIL] missing '$text'\n";
            print $logfh "$ts [FAIL] missing '$text'\n";
            $failed++;
        }
    }
    elsif ($type eq 'capture') {
        $total++;
        my $regex = $args[0];
        if ($response =~ /$regex/) {
            print "$ts [PASS] captured: $1\n";
            print $logfh "$ts [PASS] captured: $1\n";
            $passed++;
        } else {
            print "$ts [FAIL] could not capture using '$regex'\n";
            print $logfh "$ts [FAIL] could not capture using '$regex'\n";
            $failed++;
        }
    }
	elsif ($type =~ /^(\w+)\(\)$/) {
		# Generic subroutine validation
		my $subroutine = $1;  # extract subroutine name without ()
		my ($expected) = @args;

		$total++;

		if (TestValidations->can($subroutine)) 
		{
			no warnings 'once';

			$TestValidations::ts = $ts;
			$TestValidations::logfh = $logfh;

			my $result = TestValidations->$subroutine($response_oneline, $expected);
			$result ? $passed++ : $failed++;
		} 
		else 
		{
			print "$ts [FAIL] Unknown validation subroutine '$subroutine()'\n";
			print $logfh "$ts [FAIL] Unknown validation subroutine '$subroutine()'\n";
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
                print "$ts [FAIL] pin $pin direction mismatch: expected $expected_dir, got $direction\n";
                print $logfh "$ts [FAIL] pin $pin direction mismatch: expected $expected_dir, got $direction\n";
                $pass = 0;
            }
            if ($value ne $expected_value) {
                print "$ts [FAIL] read pin $pin = $value (expected $expected_value)\n";
                print $logfh "$ts [FAIL] read pin $pin = $value (expected $expected_value)\n";
                $pass = 0;
            }

            if ($pass) {
                print "$ts [PASS] read pin $pin = $expected_value [$expected_dir]\n";
                print $logfh "$ts [PASS] read pin $pin = $expected_value [$expected_dir]\n";
                $passed++;
            } else {
                $failed++;
            }
        } else {
            print "$ts [FAIL] could not find read value for pin $pin\n";
            print $logfh "$ts [FAIL] could not find read value for pin $pin\n";
            $failed++;
        }
    }
    elsif ($type eq 'write_pin') {
        $total++;
        my ($pin, $value) = @args;
        my $pattern = qr/Wrote\s+$value\s+to\s+pin\s+#\s+$pin\s+slot\s+\d+\s+\(.*?\)/i;
        if ($response =~ /$pattern/) {
            if ($response =~ /Output\s+Pin\s+$pin\b/i) {
                print "$ts [PASS] write pin $pin $value confirmed (Output)\n";
                print $logfh "$ts [PASS] write pin $pin $value confirmed (Output)\n";
                $passed++;
            } else {
                print "$ts [FAIL] write pin $pin $value confirmed, but no Output pin found\n";
                print $logfh "$ts [FAIL] write pin $pin $value confirmed, but no Output pin found\n";
                $failed++;
            }
        } else {
            print "$ts [FAIL] write pin $pin $value not confirmed\n";
            print $logfh "$ts [FAIL] write pin $pin $value not confirmed\n";
            $failed++;
        }
    }
    else {
        print "$ts [WARN] Unknown test type '$type' on line $line\n";
        print $logfh "$ts [WARN] Unknown test type '$type' on line $line\n";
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
