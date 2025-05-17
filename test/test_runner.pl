#!/usr/bin/perl

# =========================================================================
# test_runner.pl
# 
# Automated test script for board validation.
#
# Design notes:
# - Uses a dispatch table for clean dispatching of test types.
# - Validation subroutines located in test_validations.pl.
# - Uses centralized logging with logTestResult() and logit()
# - Supports continuation lines using '+' to reuse previous response to
#   a command for additional validation. Example:
# 		slot 2 | contains | Slot changed to 2 <== sends 'slot 2' verifies slot was changed to 2
# 		+ | validate_i2c() | 82 <== verifies that this I2C address was found
# 		+ | validate_i2c() | 112 <== verifies that this I2C address was found
# 		+ | validate_i2c_count() | 2 <== verifies that 2 I2C devices were found
#
# - User supplies the .test filename with -f <filename> 
# 
# Intended for internal developer use only.
# =========================================================================

use strict;
use warnings;
use Device::SerialPort;
use Time::HiRes qw(usleep);
use Data::Dumper;
use Getopt::Long;
use FindBin;
use lib $FindBin::Bin;
require "test_validations.pl";

use constant PASS => 1;
use constant FAIL => 0;

my $total = 0;
my $passed = 0;
my $failed = 0;
my $last_cmd = undef;
my $response_oneline;
my $response;
our $ts;
my $logfh;
my $test_file;
my @test_cases;
my $line_no;
my %pin_alias;
my $path_to_header_file = "../include/main.hpp";
my $expected_banner = "OCP NIC 3.0 DSFF Thermal Test Fixture";
my $cmd;
my $testcase_count = 0;

# ----- CONFIG -----
my $port_name = "/dev/tty.usbmodem1443201";
my $baud = 115200;
my $response_timeout = 5;   # seconds
my $boot_read_iterations = 15;

# --- Helper: Timestamp ---
sub timestamp {
    my @t = localtime();
    return sprintf("%04d-%02d-%02d %02d:%02d:%02d",
        $t[5]+1900, $t[4]+1, $t[3], $t[2], $t[1], $t[0]);
}

# --- Helper: Test result logger ---
sub logTestResult 
{
    my ($result, $message) = @_;
	$total++;
    if ($result) 
	{
        print "$ts \e[32m[PASS]\e[0m $message\n";
        print $logfh "$ts [PASS] $message\n";
        $passed++;
    } 
	else 
	{
        print "$ts \e[31m[FAIL]\e[0m $message\n";
        print $logfh "$ts [FAIL] $message\n";
        $failed++;
    }
    print "\n";
}

# --- Helper: Logger ---
sub logit 
{
    my $msg = shift;

    print $msg;

    # Strip ANSI escape sequences
    (my $plain = $msg) =~ s/\e\[[0-9;]*m//g;

    print $logfh $plain;
}

sub log_info 
{
    my ($msg) = @_;
    logit("$ts \e[90m[INFO]\e[0m $msg"); 
}

sub log_warn 
{
    my ($msg) = @_;
    logit("$ts \e[35m[WARN]\e[0m $msg"); 
}

# create a ref to the logger for the validation subroutines
my $logref = \&logTestResult;

# --- Command dispatch table ---
my %dispatch = (

    'contains' => sub {
		my @args = @_; 
        my $text = $args[0];
        ($response =~ /\Q$text\E/) ? logTestResult(PASS, "response contains '$text'") : logTestResult(FAIL, "'$text' not found");
    },

    'capture' => sub {
		my @args = @_; 
        my $regex = $args[0];
        if ($response =~ /$regex/) 
		{
			my $captured_text = $1;
			$captured_text =~ s/[\r\n]+$//;		# remove CR and/or LF
            logTestResult(PASS, "captured '$captured_text'");
        } 
		else 
		{
            logTestResult(FAIL, "could not capture using '$regex'");
        }
    },

	'read_pin' => sub {
		my ($expected_value, $expected_dir) = @_;
		my ($pin) = $cmd =~ /read\s+(\d+)/;

		unless (defined $pin) 
		{
			logTestResult(FAIL, "Cannot extract pin number from command: $last_cmd");
			return;
		}

		my $pattern = qr/
			\b(Input|Output)\s+         # direction
			Pin\s+$pin\s+               # pin number
			slot\s+\d+\s+               # slot
			\(.*?\)\s*=\s*              # symbolic name in parens, equals sign
			(\d)                        # value
		/xi;

		if ($response =~ /$pattern/) {
			my ($direction, $value) = ($1, $2);

			if (lc($direction) ne lc($expected_dir)) 
			{
				logTestResult(FAIL, "pin $pin direction mismatch: expected $expected_dir, got $direction");
			} 
			elsif ($value ne $expected_value) 
			{
				logTestResult(FAIL, "read pin $pin = $value (expected $expected_value)");
			} 
			else 
			{
				logTestResult(PASS, "read pin $pin = $expected_value [$expected_dir] OK");
			}
		} 
		else 
		{
			logTestResult(FAIL, "could not read value for pin $pin");
		}
	},

    'write_pin' => sub {
		my @args = @_; 
        my ($pin, $value) = @args;
        my $pattern = qr/Wrote\s+$value\s+to\s+pin\s+#\s+$pin\s+slot\s+\d+\s+\(.*?\)/i;
        if ($response =~ /$pattern/) 
		{
            if ($response =~ /Output\s+Pin\s+$pin\b/i) 
			{
                logTestResult(PASS, "write pin $pin $value confirmed (Output) OK");
            } 
			else 
			{
                logTestResult(FAIL, "write pin $pin $value confirmed, but no pin direction found");
            }
        } 
		else 
		{
            logTestResult(FAIL, "write pin $pin $value not confirmed");
        }
    },

);

sub load_pin_defines {
    my $file = "$FindBin::Bin/../include/main.hpp"; 
    open my $fh, '<', $file or die "Can't open pin defines file: $file\n";

    my $in_block = 0;
    while (<$fh>) 
	{
        chomp;
        if (/\/\/\s*>>pin definition anchor begin<</) 
		{
            $in_block = 1;
            next;
        }
        if (/\/\/\s*>>pin definition anchor end<</) 
		{
            $in_block = 0;
            last;
        }

        next unless $in_block;

        if ( /^\s*#define\s+(\w+)\s+(\d+)\b/ )
		{
            $pin_alias{$1} = $2;
        }
    }
    close $fh;
}

#########################################
# Test runner script starts here
#########################################

# load pin defines from source 'include' directory main.hpp
load_pin_defines();

$ts = timestamp();

# get command line options
GetOptions('f=s' => \$test_file) or die "Usage: $0 -f <filename>\n";

if ( not defined $test_file or not -f $test_file ) 
{
    die "Missing -f <filename> or .test file '$test_file' does not exist\n";
}

# create log filename from input filename
(my $logfile = $test_file) =~ s/\.test$/.out/;

# --- Setup serial port ---
our $port = Device::SerialPort->new($port_name) or die "Cannot open $port_name\n";
$port->baudrate($baud);
$port->databits(8);
$port->parity("none");
$port->stopbits(1);
$port->read_char_time(0);
$port->read_const_time(2000); # 2 second read timeout

# --- Open log file ---
open $logfh, '>', $logfile or die "Cannot open log file $logfile\n";

# --- Parse .test file into linear test cases ---
open my $fh, '<', $test_file or die "Cannot open $test_file\n";

# read the .test file into memory
while (<$fh>) {
    chomp;

    # Skip blank lines and comments
    next if /^\s*$/ || /^\s*#/;

    my $line_number = $.;

    # Parse command line
    my ($cmd, $type, @args) = split /\s*\|\s*/;

    # Push into test case list regardless (in case you want full info later)
    push @test_cases, {
        cmd  => $cmd,
        type => $type,
        args => \@args,
        line => $line_number
    };

    # Count only real test commands
    $testcase_count++ unless $cmd eq "sleep" or $cmd eq "test_info";
}

close $fh;

log_info("$testcase_count test cases read from $test_file");

# clear any existing serial data from board
$port->lookclear();

# --- Boot output capture ---
log_info("Waiting for board startup messages...\n");

my $boot_log = '';
for (1..$boot_read_iterations) 
{
    my ($count, $chunk) = $port->read(512);
    last unless $count;
    $boot_log .= $chunk;
    sleep(0.2);
}

# Validate that boot output is present and contains expected banner string
if (!$boot_log) 
{
    logTestResult(FAIL, "Boot output is empty — board may not have started.");
    exit 1;
}
else
{
	logTestResult(PASS, "Boot output captured");
	$testcase_count++;
	log_info("Internal test case added, new total is $testcase_count");
}

logit("Boot output:\n$boot_log\n");

# sanity check to make sure board output the expected boot info
if (index($boot_log, $expected_banner) == -1) 
{
    logTestResult(FAIL, "Expected banner '$expected_banner' not found in boot output.");
    exit 1;
}
else
{
	logTestResult(PASS, "Boot banner found. Board startup successful.\n");
	$testcase_count++;		# update count to reflect internal boot banner test (not in .test file)
	log_info("Internal test case added, new total is $testcase_count");
}

# parse 'OCP NIC 3.0 DSFF Thermal Test Fixture V1.0.8 Board Rev X02' (grab the board revision)
if ( $boot_log =~ /Board Rev X(\d+)/ )
{
	if ( defined($1) )
	{
		log_info("Testing on board revision X$1\n");
	}
	else
	{
		log_warn("Cannot read board revision");
	}
}

# TODO align with firmware boot error messages
if ( $boot_log =~ /(ERROR|FAIL)/i ) 
{
    log_warm("Boot output contains potential error(s)! Check boot output carefully.\n");
}

logit("\n=== Starting test cases; Input file: $test_file ($testcase_count test cases) ===\n\n");

# --- Run each test case ---
foreach my $test (@test_cases) 
{
    $cmd = $test->{cmd};
    my $type = $test->{type};
    my @args = @{ $test->{args} };
    my $line = $test->{line};
	$line_no = sprintf("%3d", $line);

	if ( $cmd eq 'test_info' )
	{
		# format is test_info | title | description to identify a test case
		print "$ts \e[36m[TEST] $type :: @args\e[0m\n";
		print $logfh "$ts [TEST] $type :: @args\n";
		next;
	}

	logit("$ts \e[90m[LINE]\e[0m $line_no: $cmd :: $type :: @args\n");

    $ts = timestamp();

	# sleep is a local command neither dispatched nor subroutine based
    if ($cmd eq 'sleep') 
	{
        my $duration_ms = $args[0] || 0;
        my $comment = $args[1] || 'no comment provided for this sleep delay';

        log_info("Sleeping for $duration_ms msec :: $comment\n\n");
        usleep($duration_ms * 1000);
        next;
    }

	# process commands from the .test file
    if ($cmd =~ /^\s*\+\s*$/) 
	{
        $cmd = $last_cmd;

        logit("$ts \e[90m[CONT]\e[0m $line_no: $cmd :: $type :: @args\n");
    } 
	else 
	{
		# save command for continuation lines
        $last_cmd = $cmd;

		# for read and write commands, allow use of symbolic names for pins
		# eg READ MAIN_PWR_EN
		if ($cmd =~ /^(read|write)\b/) 
		{
			$cmd =~ s/\b(\w+)\b/
				exists $pin_alias{$1} ? $pin_alias{$1} : $1
			/eg;
		}

        $port->write("$cmd\r\n");
        usleep(100_000);
		$line_no = sprintf("%3d", $line);
        logit("$ts \e[33m[SENT]\e[0m '$cmd'\n");		# FIXME?

        my $start_time = time();
        $response = '';

        while (time() - $start_time < $response_timeout) 
		{
            my ($count, $chunk) = $port->read(512);
            if ($count) 
			{
                $response .= $chunk;
                last if ($chunk =~ /dsff[1]>$/);
            } 
			else 
			{
                usleep(200_000);
            }
        }

        $response ||= '';
        $response =~ s/^[^\r\n]*[\r\n]+//;
        $response =~ s/^dsff\[\d+\]>\s*//mg;

        ($response_oneline = $response) =~ s/[\r\n]+/ /g;
        $response_oneline =~ s/\s+/ /g;

        my $ts_resp = timestamp();
        logit("$ts_resp \e[34m[RECV]\e[0m $response_oneline\n");
    }

    ### --- Evaluate the test type ---
    if ($type =~ /^(\w+)\(\)$/) 
	{
		# validation subroutine setup
        my $subroutine = $1;
        my ($expected) = @args;


        if (TestValidations->can($subroutine)) 
		{
			# suppress warning about only using once
			no warnings 'once';

			# if the subroutine exists, prep to call it
            $TestValidations::ts = $ts;
            $TestValidations::logger = $logref;

			# call the subroutine; it logs errors and udpates metrics
            TestValidations->$subroutine($response_oneline, $expected);
        } 
		else 
		{
            logTestResult(FAIL, "Unknown validation subroutine '$subroutine()'");
        }
    } 
	elsif (exists $dispatch{$type}) 
	{
		# use the dispatch subroutine for the test type - void calls because
		# subroutines call logger which handles pass/fail and total metrics
        $dispatch{$type}->(@args);
    } 
	else 
	{
        logTestResult(FAIL, "Unknown test type '$type' on line $line");
    }

    logit("\n");
}

$port->close;

logit("\n=== TEST SUMMARY ===\n");
logit("Total tests:\t$total\n");
logit("Passed:      \t$passed\n");
logit("Failed:      \t$failed\n");

# sanity check for skipped tests or premature function exits
if ( $total != $testcase_count )
{
	logTestResult(FAIL, "Mismatch between test cases ($testcase_count) in input file and tests actually run ($total)!");
}

print "\n";

if ($failed > 0) 
{
	print "\e[31m";  # Start red
   	print "*****    *     *****   *         \n";
   	print "*       * *      *     *         \n";
   	print "***    *****     *     *         \n";
   	print "*      *   *     *     *         \n";
   	print "*      *   *   *****   *****     \n";
	print "\e[0m";    # Reset
    print $logfh "\nOverall result: FAIL $failed test case(s)\n";
} 
else 
{
	print "\e[32m";  # Start green
   	print "****     *     ****    ****    \n";
   	print "*  *    * *   *       *        \n";
   	print "***    *****   ***     ***     \n";
   	print "*      *   *      *       *    \n";
   	print "*      *   *  ****    ****     \n";
	print "\e[0m";    # Reset
    print $logfh "\nOverall result: PASS\n";
}

close $logfh;
