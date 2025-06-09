package TestValidations;

use strict;
use warnings;
use Data::Dumper;

# logging functionsin test_runner.pl
our $logger;				# logTestResult()
our $log_info;
our $log_warn;
our $internal_testcases;   	# imported from test_runner.pl

use constant PASS => 1;
use constant FAIL => 0;

my %stored_presence_pins = ();

sub count_internal_testcases 
{
    my ($desc, $count) = @_;
    $count = 1 unless defined $count;

    $$internal_testcases += $count;
    $log_info->("Internal testcase(s) added: $desc (+$count), new total = $$internal_testcases\n");
}

sub val_i2c_addr 
{
	shift; # drop package name
    my ($response, $expected) = @_;
    my $rc;

    # Parse I2C addresses from response
    my %found_i2c_map = ();
    while ( $response =~ /Found device at address (\d+)/g )
    {
        $found_i2c_map{$1} = 1;
    }

    if ($found_i2c_map{$expected})
	{
		$logger->(PASS, "found I2C address '$expected'");
        $rc = PASS;
    } 
	else 
	{
        my $found_list = join(", ", sort keys %found_i2c_map) || "none";
		$logger->(FAIL, "I2C address '$expected' not found. Devices found: '$found_list'");
        $rc = FAIL;
    }

    return $rc;
}

sub val_i2c_cnt
{
	shift; # drop package name
    my ($response, $expected) = @_;
    my $rc;
	my $found = 0;

    # Parse I2C addresses from response
    my %found_i2c_map = ();
    while ( $response =~ /Found device at address (\d+)/g)
    {
        $found_i2c_map{$1} = 1;
		$found++;
    }

    if ($found >= $expected) 
	{
		$logger->(PASS, "found $found I2C devices (minimum expected $expected)");
        $rc = PASS;
    } 
	else 
	{
        my $found_list = join(", ", sort keys %found_i2c_map) || "none";
		$logger->(FAIL, "only $found I2C devices found, expected at least $expected. Found addresses: $found_list");
        $rc = FAIL;
    }

    return $rc;
}

sub val_scan {
    shift;  # drop package name if invoked as Class::method
    my ($response, $expected) = @_;

    if ($response =~ /shift register \d+: (\w{8})/) 
	{
        my $value = $1;

        if (uc($value) eq "FFFFFFFF") 
		{
            $logger->(FAIL, "Scan chain shift register is all 1s (FFFFFFFF)");
            return FAIL;
        } 
		elsif ( $value eq "00000000" )
		{
            $logger->(FAIL, "Scan chain shift register is all 0s (00000000)");
            return FAIL;
        } 
		else 
		{
            $logger->(PASS, "Scan chain shift register is valid: $value");
            return PASS;
        }
    } 
	else 
	{
        $logger->(FAIL, "Could not extract shift register value from response");
        return FAIL;
    }
}

sub presence 
{
	shift;
    my ($response, @args) = @_;
    my $expected_text = $args[0] // '';
    $expected_text =~ s/^\s+|\s+$//g;

    if ($expected_text ne '' && $response !~ /\Q$expected_text\E/) 
	{
        $logger->(FAIL, "Expected text '$expected_text' not found in response");
        return;
    } 
	else 
	{
        $logger->(PASS, "Found expected card presence text: '$expected_text'");
    }

    # Clear and parse PRSNTB pins from response
    %stored_presence_pins = ();

    if ($response =~ /slot\s+1:\s+([0-9A-Fa-f])/) 
	{
        my $hex = hex($1);
        for my $i (0..3) 
		{
            $stored_presence_pins{"PRSNTB${i}_N"} = ($hex >> $i) & 1;
            $log_info->("Captured PRSNTB${i}_N = $stored_presence_pins{\"PRSNTB${i}_N\"} from slot 1\n");
        }
    }

	if ($response =~ /slot\s+2:\s+([0-9A-Fa-f])/) 
	{
		my $hex = hex($1);
		for my $i (0..3) 
		{
			my $pin = "PRSNTB${i}_OCP2_N";
			my $bit = ($hex >> $i) & 1;
			$stored_presence_pins{$pin} = $bit;
			$log_info->("Captured $pin = $bit from slot 2\n");
		}
	}

	# update the testcase count - first check above is counted by
	# the test runner; this additional step has to be counted now
	count_internal_testcases("pin capture");

    if (%stored_presence_pins) 
	{
		$logger->(PASS, "PRSNTBn pins captured from cards output");
	}
	else
	{
        $logger->(FAIL, "No PRSNTB pins captured from cards output");
    }
}

# map of pin names between firmware and scan chain (spec) names
# left col is firmware name, right column is scan chain name
# one table per slot because the firmware names differ between slots
# firmware_name => [ spec_name_in_scan, is_inverted, ?? ]
my %pin_spec_map = (
	# Slot 1
	'PRSNTB0_N'      => [ 'PRSNTB[0]_P#', 0, undef ],
	'PRSNTB1_N'      => [ 'PRSNTB[1]_P#', 0, undef ],
	'PRSNTB2_N'      => [ 'PRSNTB[2]_P#', 0, undef ],
	'PRSNTB3_N'      => [ 'PRSNTB[3]_P#', 0, undef ],

	# Slot 2
	'PRSNTB0_OCP2_N' => [ 'PRSNTB[0]_P#', 0, undef ],
	'PRSNTB1_OCP2_N' => [ 'PRSNTB[1]_P#', 0, undef ],
	'PRSNTB2_OCP2_N' => [ 'PRSNTB[2]_P#', 0, undef ],
	'PRSNTB3_OCP2_N' => [ 'PRSNTB[3]_P#', 0, undef ],

# issue #30 - these are not wired to any slot!
	# 'TEMP_WARN'      => [ 'TEMP_WARN_N',  1, 0 ],
	# 'TEMP_CRIT'      => [ 'TEMP_CRIT_N',  1, 0 ],
    # 'WAKE_N'         => [ 'WAKE_N',       0, 1 ],
    # 'FAN_ON_AUX'     => [ 'FAN_ON_AUX',   0, 0 ],
);

sub parseHexDump {
	shift;
    my ($response) = @_;

    my @lines = split /\n/, $response;
    my @hex_bytes;

    foreach my $line (@lines) {
        # Remove CLI prompt like 'dsff[1]>'
        $line =~ s/^.*?>\s*//;

        # Remove ASCII side-dump if present
        $line =~ s/\s*\|.*$//;

        # Extract hex byte pairs
        push @hex_bytes, ($line =~ /\b([0-9A-Fa-f]{2})\b/g);
    }

	print Dumper \@hex_bytes;
	
    return @hex_bytes;
}

sub val_pins 
{
    shift;
    my ($response, @args) = @_;
	my $slot = $args[0] // 1;  # default to slot 1
    my %scan = ();

    # Parse scan response
    while ($response =~ /\b(?![0-9A-F]{8}\b)([A-Z0-9_\[\]#]+)\s+([01])/g) 
	{
        my ($pin, $val) = ($1, $2);
        $scan{$pin} = $val;
    }

    my $passed = 0;
	my $pin_check_count = 0;

    for my $fw_pin (sort keys %pin_spec_map) 
	{
        my ($spec_pin, $invert, $expected_static) = @{$pin_spec_map{$fw_pin}};
        if (!exists $scan{$spec_pin}) 
		{
            log_warn("Skipping $fw_pin: no scan result for $spec_pin\n");
            next;
        }

		# Skip PRSNTB pins from the other slot
		next if ($slot == 1 && $fw_pin =~ /_OCP2_N$/);
		next if ($slot == 2 && $fw_pin !~ /_OCP2_N$/ && $fw_pin =~ /^PRSNTB\d+_N$/);

        my $scan_val = $scan{$spec_pin};
        my $logical_scan_val = $invert ? 1 - $scan_val : $scan_val;

        my $expected = defined $expected_static
            ? $expected_static
            : exists $stored_presence_pins{$fw_pin}
                ? $stored_presence_pins{$fw_pin}
                : undef;

        $pin_check_count++;

        if (!defined $expected) 
		{
            $logger->(FAIL, "$fw_pin has no expected value");
            next;
        }

		my $invMsg = $invert ? "inverted)" : ")";
		
        if ($logical_scan_val eq $expected) 
		{
            $logger->(PASS, "$fw_pin = $logical_scan_val (from scan chain $spec_pin = $scan_val $invMsg");
            $passed++;
        } 
		else 
		{
            $logger->(FAIL, "$fw_pin = $logical_scan_val (from scan chain $spec_pin = $scan_val $invMsg, expected $expected");
        }
    }

    $log_info->("Validated $passed of $pin_check_count scan-linked pins.\n");

	# update internal testcases: -1 is because 1 of these is counted by the test runner
	# we just need to update the other pin checks
	count_internal_testcases("pin checks", $pin_check_count-1);
}




1;  # End of package

