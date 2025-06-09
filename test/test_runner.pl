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
no warnings 'once';
use Device::SerialPort;
use Time::HiRes qw(usleep);
use Data::Dumper;
use Getopt::Long;
use FindBin;
use File::Path qw(make_path);
use POSIX qw(strftime);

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
my %config;
my $loop_counter = 1;
my $loops_to_run = 1;		# default if -c <loops> is not in command line
my $loop_no = 0;			# start at zero so first loop is loop #1
my $total_elapsed = 0;
my $loop_elapsed;
my $overall_start;
my $loop_start;
my $exit_on_error = 0;
my $iteration_delay_sec = 20;


# ----- CONFIG -----
my $port_name;
my $baud = 115200;
my $response_timeout = 5;   # seconds
my $boot_read_iterations = 15;

our $internal_testcases = 0;
$TestValidations::internal_testcases = \$internal_testcases;  # <== pass as reference

##
# @brief Convert current timestamp in human form.
#
# @return String formatted
#
sub timestamp 
{
    my @t = localtime();
    return sprintf("%04d-%02d-%02d %02d:%02d:%02d",
        $t[5]+1900, $t[4]+1, $t[3], $t[2], $t[1], $t[0]);
}

##
# @name			logTestResult()
# @brief 		Logs the result of a test case with timestamp and color-coded output.
#
# @param[in] 	result 	Boolean indicating pass (true) or fail (false).
# @param[in] 	message Description of the test case result to display and log.
# @return 		None.
#
sub logTestResult 
{
    my ($result, $message) = @_;

	$ts = timestamp();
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

	if ($result eq FAIL && $exit_on_error) 
	{
		print "❌ Test failure and 'ERROR_EXIT' is set — aborting $test_file execution\n";
		exit(1);
	}

}

# --- Helper: Logger w/out timestamp or [TYPE] ---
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

	$ts = timestamp();
    logit("$ts \e[90m[INFO]\e[0m $msg"); 
}

sub log_warn 
{
    my ($msg) = @_;

	$ts = timestamp();
    logit("$ts \e[35m[WARN]\e[0m $msg"); 
}

##
# @name			load_config()
# @brief 		Loads configuration file 
# @param[in]	config filename
# @return 		None
#
sub load_config 
{
    my ($filename) = @_;

    open my $fh, '<', $filename or die "Cannot open config file '$filename': $!\n";
    while (<$fh>) {
        chomp;
        next if /^\s*$/ || /^\s*#/;  # Skip blank lines and comments
        if (/^\s*([^=]+?)\s*=\s*(.+?)\s*$/) {
            my ($key, $val) = (uc($1), $2);
            $config{$key} = $val;
        }
    }

    close $fh;
#	log_info("Loaded board configuration and test settings from $filename\n");
}

sub load_pin_defines 
{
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

		# parse the symbolic name - skip the ending port/pin comment
        if ( /^\s*#define\s+(\w+)\s+(\d+)\b/ )
		{
            $pin_alias{$1} = $2;
        }
    }

	my $symbols = scalar keys %pin_alias;
	if ( $symbols lt $config{NUM_PINS} )
	{
		log_warn("Loaded $symbols pin defines, expected $config{NUM_PINS}\n");
	}
	else
	{
		log_info("Loaded $symbols pin defines OK\n");
	}
    close $fh;
}

##
# @name			format_elapsed()
# @brief 		Convert elapsed time in seconds to HH:MM:SS format.
#
# @param[in] 	seconds 	Elapsed time in seconds.
# @return 		String formatted as HH:MM:SS.
#
sub format_elapsed {
    my $seconds = shift;

    my $hours   = int($seconds / 3600);
    my $minutes = int(($seconds % 3600) / 60);
    my $secs    = $seconds % 60;

    return sprintf("%02d:%02d:%02d", $hours, $minutes, $secs);
}

# --- Command dispatch table (for 'built-in' commands) ---
my %dispatch = (

    'match' => sub {
		my @args = @_; 
        my $text = $args[0];

		# trim leading/trailing whitespace from text in .test file
		$text =~ s/^\s+|\s+$//g;

		# attempt to match text with board response
        ($response =~ /\Q$text\E/) ? logTestResult(PASS, "response contains '$text'") : logTestResult(FAIL, "'$text' not matched in board response");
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
			logTestResult(FAIL, "Cannot extract pin number from command: $cmd");
			return;
		}

		my $pattern = qr/
			\b(Input|Output)\s+         # direction
			Pin\s+$pin\s+               # pin number
			slot\s+\d+\s+               # slot
			\(.*?\)\s*=\s*              # symbolic name in parens, equals sign
			(\d)                        # value
		/xi;

		if ($response =~ /$pattern/) 
		{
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
		my ($expected) = @_;
		my ($pin) = $cmd =~ /write\s+(\S+)\s+\S+/;

		unless (defined $pin && defined $expected) 
		{
			logTestResult(FAIL, "write_pin: missing pin or expected value");
			return;
		}

		my $pattern = qr/Wrote\s+\Q$expected\E\s+to\s+pin\s+#\s+\Q$pin\E\s+slot\s+\d+\s+\(.*?\)/i;

		if ($response =~ $pattern) 
		{
			logTestResult(PASS, "Write pin $pin $expected confirmed OK");
		} 
		else 
		{
			logTestResult(FAIL, "Write pin $pin $expected not confirmed");
		}
	},

);

#########################################
# Test runner script starts here
#########################################

# create refs to the logging functions for the validation subroutines
our $logref = \&logTestResult;
our $log_info = \&log_info;
our $log_warn = \&log_warn;

$ts = timestamp();
$overall_start = time();

# get command line options
GetOptions(
	'f=s' => \$test_file,
	'c=i' => \$loops_to_run,
) or die "Usage: $0 -f <testfile> [-c <loop_count>]\n";

if ( not defined $test_file or not -f $test_file ) 
{
    die "Missing -f <filename> or '$test_file' does not exist\n";
}

# load board configuration and settings
load_config("dsff.conf");

# Ensure OUTDIR exists
my $outdir = $config{OUTDIR};
make_path($outdir) unless -d $outdir;

# Generate timestamp
my $tsf = strftime("%Y%m%d_%H%M%S", localtime());

# Create output filename from test file
(my $basefile = $test_file) =~ s/\.test$//;
my $logfile = "$outdir/${basefile}_$tsf.out";

# --- Open log file ---
open $logfh, '>', $logfile or die "Cannot open log file $logfile\n";

# override script defaults with config file if found in config file
$exit_on_error = $config{ERROR_EXIT} // 0;
$port_name = $config{SERIAL_PORT}; # else allow it to fail
$baud = $config{BAUDRATE} // $baud;
$response_timeout = $config{RESPONSE_TIMEOUT_SEC} // $response_timeout;
$boot_read_iterations = $config{BOOT_READ_ITERATIONS} // $boot_read_iterations;
$path_to_header_file = $config{PIN_HEADER_PATH} // $path_to_header_file;
$expected_banner = $config{EXPECTED_BANNER} // $expected_banner;
$iteration_delay_sec = $config{ITERATION_DELAY_SEC} // $iteration_delay_sec;

# load pin defines from ../src/include/main.hpp 
load_pin_defines();

# --- Setup serial port ---
our $port = Device::SerialPort->new($port_name) or die "Cannot open $port_name\n";
$port->baudrate($baud);
$port->databits(8);
$port->parity("none");
$port->stopbits(1);
$port->read_char_time(0);
$port->read_const_time(2000); # 2 second read timeout

open my $fh, '<', $test_file or die "Cannot open $test_file\n";

# read the .test file into memory
while (<$fh>) 
{
    chomp;

    # Skip blank lines and comments
    next if /^\s*$/ || /^\s*#/;

    my $line_number = $.;

    # Parse command line
    my ($cmd, $type, @args) = split /\s*\|\s*/;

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

log_info("$testcase_count test cases read from $test_file\n");
my $testcases_in_file = $testcase_count;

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
	$internal_testcases++;
	log_info("Internal testcase added: boot output capture, new total is $internal_testcases\n");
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
	logTestResult(PASS, "Boot banner found. Board startup successful.");
	$internal_testcases++;
	log_info("Internal testcase added: boot banner presence, new total is $internal_testcases\n");
}

if ($boot_log =~ /V([\d\.]+)/) 
{
	my $fw = $1;
	if ($fw eq $config{FIRMWARE_VERSION}) 
	{
		logTestResult(PASS, "Firmware version '$fw 'OK\n");
		$internal_testcases++;
		log_info("Internal testcase added: firmware version, new total is $internal_testcases\n");
	} 
	else 
	{
		logTestResult(FAIL, "Firmware version mismatch: Exp: '$config{FIRMWARE_VERSION}', Act: '$fw'");
		exit(1);
	}
} 
else 
{
	logTestResult(FAIL, "Firmware version not found in boot output");
	exit(1);
}

# parse 'OCP NIC 3.0 DSFF Thermal Test Fixture V1.0.8 Board Rev X02' (grab the board revision)
my $board_rev;
if ( $boot_log =~ /Board Rev (X\d+)/ )
{
	if ( defined($1) )
	{
		$board_rev = $1;
		if ( $board_rev eq $config{BOARD_REVISION} )
		{
			logTestResult(PASS, "Captured board revision $board_rev\n");
		}
		else
		{
			logTestResult(FAIL, "Board rev error: Exp: $config{BOARD_REVISION} Act: $board_rev\n");
			exit(1);
		}

		$internal_testcases++;
		log_info("Internal testcase added: board revision, new total is $internal_testcases\n");
	}
	else
	{
		logTestResult(FAIL, "Cannot parse board revision from boot output.");
		exit(1);
	}
}

# TODO align with firmware boot error messages
if ( $boot_log =~ /(ERROR|FAIL)/i ) 
{
    log_warn("Boot output contains potential error(s)! Check boot output carefully.\n");
}

log_info("$internal_testcases internal testcases added to test load during test init\n");
log_info("Input file:\t$test_file\n");
log_info("Testcases:\t$testcase_count\n");
log_info("Iterations:\t$loops_to_run\n") if ( $loops_to_run > 1 );
log_info("=== S T A R T I N G   T E S T ===\n\n");

$loop_counter = $loops_to_run;
while ( $loop_counter-- )
{
	$loop_start = time();
	if ( $loops_to_run > 1 )
	{
		$loop_no++;
		log_info("=== Starting test iteration $loop_no of $loops_to_run ===\n");
	}

	# --- Run each test case ---
	foreach my $test (@test_cases) 
	{
		$ts = timestamp();

		$cmd = $test->{cmd};
		my $type = $test->{type};
		my @args = @{ $test->{args} };
		my $line = $test->{line};
		$line_no = sprintf("%3d", $line);

		# Normalize built-in types if written as function-style (e.g., match() → match)
		my %builtin_validators = map { $_ => 1 } qw(match capture read_pin write_pin sleep);
		if ($type =~ /^(\w+)\(\)$/ && $builtin_validators{$1}) {
			$type = $1;
		}

		# split command if it has more than one token for local functions
		my ($base_cmd, $cmd_arg) = split(/\s+/, $cmd, 2);

		if ( $base_cmd eq 'test_info' )
		{
			# format is test_info | description to identify a test case
			print "$ts \e[36m[TEST] $type :: @args\e[0m\n";
			print $logfh "$ts [TEST] $type :: @args\n";
			next;
		}

		# log the actual line from the .test file
		logit("$ts \e[90m[LINE]\e[0m $line: $cmd :: $type :: @args\n");

		# sleep is a local command neither dispatched nor subroutine-based		
		if ($base_cmd eq 'sleep') 
		{
			my $duration_sec = $cmd_arg;
			my $comment = join(' ', @args[1..$#args]) || 'delay $duration_sec seconds';

			$ts = timestamp();
			log_info("Sleeping for $duration_sec sec :: $comment\n\n");
			sleep($duration_sec);
			$ts = timestamp();
			next;
		}

		# process commands from the .test file that's in memory
		if ($cmd =~ /^\s*\+\s*$/) 
		{
			# continuation line: re-use last command for another validation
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

			eval {
				my $written = $port->write("$cmd\r\n");

				unless (defined $written) {
					die "Serial port send returned undef for command: $cmd\n";
				}

				if ($written != length("$cmd\r\n")) {
					die "Serial port only wrote $written of " . length("$cmd\r\n") . " bytes for command: $cmd\n";
				}

				1;  # signal success
			} or do {
				my $error = $@ || 'Unknown error';
				print STDERR "Serial port write failed: $error";
				exit 1;
			};

			usleep(100_000);
			$line_no = sprintf("%3d", $line);
			logit("$ts \e[33m[SENT]\e[0m '$cmd'\n");		# FIXME?

			my $start_time = time();
			$response = '';

			while (time() - $start_time < $response_timeout) 
			{
				my ($count, $chunk);

				eval {
					($count, $chunk) = $port->read(512);

					unless (defined $count && defined $chunk) {
						die "Serial port read returned undef values. Check connection & retry.\n";
					}

					1;  # success flag
				} or do {
					my $error = $@ || 'Unknown error';
					print STDERR "Serial port read failed: $error";
					exit 1;
				};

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
				$TestValidations::log_info = $log_info;
				$TestValidations::log_warn = $log_warn;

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

	if ( $loops_to_run > 1 )
	{
		$loop_elapsed = time() - $loop_start;
		my $format = format_elapsed($loop_elapsed);
		log_info("Iteration elapsed time: $format\n");

		$ts = timestamp();
		log_info("Sleeping for $iteration_delay_sec sec :: iteration delay\n\n");

		sleep($config{'ITERATION_DELAY_SEC'}) if $config{'ITERATION_DELAY_SEC'};

		sleep(20);
		$ts = timestamp();
	}
}

$port->close;
my $expected_total = $internal_testcases + ($loops_to_run * $testcase_count);
$total_elapsed = time() - $overall_start;
my $format = format_elapsed($total_elapsed);

logit("\n======= TEST SUMMARY =======\n");
logit("Elapsed time:       \t$format\n");
logit("Iterations:         \t$loops_to_run\n") if $loops_to_run > 1;
logit("Testcases:          \t$testcase_count from $test_file\n");
logit("Internal testcases: \t$internal_testcases\n");
logit("TOTAL TESTS:        \t$expected_total\n\n");
logit("Tests run:          \t$total\n");
logit("Passed:             \t$passed\n");
logit("Failed:             \t$failed\n");

# sanity check for skipped tests or premature function exits

if ( $total != $expected_total )
{
	print "\n";
	log_warn("Mismatch between testcase count ($expected_total) in input file and tests actually run ($total)!");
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
    print $logfh "\nOverall result: FAIL -- $failed test case(s) failed\n";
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
