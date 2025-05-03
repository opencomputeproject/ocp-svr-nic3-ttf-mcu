#!/usr/bin/perl
use strict;
use warnings;
use Device::SerialPort;

my $total = 0;
my $passed = 0;
my $failed = 0;

# ----- CONFIG -----
my $port_name = "/dev/tty.usbmodem1443201";
my $baud = 115200;
my $test_file = "test_cases.txt";
# ------------------

my $port = Device::SerialPort->new($port_name) or die "Cannot open $port_name\n";
$port->baudrate($baud);
$port->databits(8);
$port->parity("none");
$port->stopbits(1);
$port->read_char_time(0);
$port->read_const_time(2000); # 2 second read timeout

# --- Read test file ---
open my $fh, '<', $test_file or die "Cannot open $test_file\n";

my %commands;
while (<$fh>) {
    chomp;
    next if /^\s*$/ || /^#/;
    my ($cmd, $type, @args) = split /\s*\|\s*/;
    push @{ $commands{$cmd} }, [$type, @args];
}
close $fh;

$port->lookclear();

print "=== Capturing boot output ===\n";
my $boot_log = '';
for (1..15) {  # 15 reads (adjust duration as needed)
    my ($count, $chunk) = $port->read(512);
    last unless $count;
    $boot_log .= $chunk;
    sleep(0.2);  # Pause slightly between reads
}

print "Boot output:\n$boot_log\n";

# Optional: Check for 'ERROR' or other keywords
if ($boot_log =~ /(ERROR|FAIL)/i) {
    print "[WARNING] Boot output contains potential error(s)!\n";
}

print "=== Starting test cases ===\n\n";

# --- Run tests ---
foreach my $cmd (keys %commands) {
    print "=== Running command: $cmd ===\n";
    $port->write("$cmd\r\n");
    sleep(1);  # Allow firmware time to respond

    # --- Read response (multi-line support) ---
    my $response = '';
    for (1..10) {  # Read up to 10 chunks (adjust as needed)
        my ($count, $chunk) = $port->read(512);
        last unless $count;
        $response .= $chunk;
        last if $chunk =~ /Scan complete|pins complete|> $/;  # crude end of response detection
    }

    $response ||= '';
    print "Response:\n$response\n";

    my @found_i2c = ($response =~ /Found device at address (\d+)/g);
    my %found_i2c_map = map { $_ => 1 } @found_i2c;

    foreach my $test (@{ $commands{$cmd} }) {
        my ($type, @args) = @$test;

        if ($type eq 'contains') {
			$total++;
            my $text = $args[0];
            if ($response =~ /\Q$text\E/) {
                print "[PASS] contains '$text'\n";
				$passed++;
            } else {
                print "[FAIL] missing '$text'\n";
				$failed++;
            }
        }
        elsif ($type eq 'validate') {
			$total++;
            my ($pin, $name, $dir, $state) = @args;
#            my $pattern = sprintf('%s\\s+%s\\s+%s\\s+%s', $pin, $name, quotemeta($dir), $state);
			my $pattern = qr/\b$pin\s+$name\s+\Q$dir\E\s+$state\b/;

			if ($response =~ /$pattern/) {
				print "[PASS] validate pin $pin $name $dir $state\n";
				$passed++;
			} else {
				print "[FAIL] pin $pin $name not matching $dir $state\n";
				$failed++;
			}

        }
        elsif ($type eq 'capture') {
			$total++;
            my $regex = $args[0];
            if ($response =~ /$regex/) {
                print "[PASS] captured: $1\n";
				$passed++;
            } else {
                print "[FAIL] could not capture using '$regex'\n";
				$failed++;
            }
        }
        elsif ($type eq 'validate_i2c') {
			$total++;
            my $expected = $args[0];
            if ($found_i2c_map{$expected}) {
                print "[PASS] found I2C address $expected\n";
				$passed++;
            } else {
                print "[FAIL] I2C address $expected not found\n";
				$failed++;
            }
        }
        elsif ($type eq 'validate_i2c_count') {
			$total++;
            my $expected = $args[0];
            my $found = scalar @found_i2c;
            if ($found >= $expected) {
                print "[PASS] found $found I2C devices (minimum expected $expected)\n";
				$passed++;
            } else {
                print "[FAIL] only $found I2C devices found, expected at least $expected\n";
				$failed++;
            }
        }
        else {
            print "[WARN] Unknown test type '$type'\n";
			last;
        }
    }

    print "\n";
}

$port->close;

print "\n=== TEST SUMMARY ===\n";
print "Total tests: $total\n";
print "Passed:      $passed\n";
print "Failed:      $failed\n";

if ($failed > 0) {
    print "Overall result: FAIL\n";
} else {
    print "Overall result: PASS\n";
}


