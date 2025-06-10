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

our @saved_eeprom_dump_bytes;

sub parse_hex_dump {
    shift;                     # drop the invocant
    my ($response) = @_;       # entire dump without newlines

    @saved_eeprom_dump_bytes = ();   # clear previous data

	$response =~ s/dsff\[[12]\]>\s*//g;

	# 1. Remove everything between pipes, including the pipes and surrounding whitespace.
	# This eliminates the human-readable ASCII representation.
	$response =~ s/\|\s*[^|]*?\s*\|//g;

	# 2. Extract only valid 2-character hexadecimal pairs.
	# This is the most crucial step for robustness.
	my @hex_pairs;
	while ($response =~ /([0-9a-fA-F]{2})/g) {
		push @hex_pairs, $1;
	}

	# 3. Join the extracted hex pairs with a single space.
	$response = join ' ', @hex_pairs;

    # Convert to integers and store
    push @saved_eeprom_dump_bytes, map { hex($_) } @hex_pairs;
}

# Function to search for a byte sequence within a larger byte array
sub find_byte_sequence {
    my ($main_array_ref, $sequence_array_ref) = @_;

    my @main_array = @$main_array_ref;
    my @sequence = @$sequence_array_ref;

    my $main_len = scalar @main_array;
    my $seq_len = scalar @sequence;

    return -1 if $seq_len == 0;         # Can't search for an empty sequence
    return -1 if $seq_len > $main_len; # Sequence can't be longer than the main array

    # Sliding window search
    for (my $i = 0; $i <= $main_len - $seq_len; $i++) {
        my $match = 1; # Assume a match for the current window
        for (my $j = 0; $j < $seq_len; $j++) {
            # If any byte in the window doesn't match the sequence, it's not a match
            if ($main_array[$i + $j] != $sequence[$j]) {
                $match = 0;
                last; # No need to check further in this window
            }
        }
        if ($match) {
            return $i; # Full sequence match found at this index
        }
    }

    return -1; # Sequence not found anywhere in the array
}

our %fru_data;

sub ascii_to_decimal_bytes {
    my ($ascii_string) = @_;
    my @decimal_bytes;
    foreach my $char (split //, $ascii_string) {
        push @decimal_bytes, ord($char);
    }
    return @decimal_bytes;
}

sub parse_show_data {
    shift;                       # drop the invocant
    my ($response) = @_;

	# First, remove the "dsff[n]>" prompt if it's present at the end
	$response =~ s/dsff\[\d+\]>\s*$//;

	my %fru_data = (); # Initialize an empty hash

	# 1. Normalize all sequences of multiple spaces to a single space.
	#    This is still crucial for consistent matching, regardless of fixed positions.
	$response =~ s/\s+/ /g;

	# 2. Extract Manufacturer
	#    Manufacturer: (data) Product
	if ($response =~ /Manufacturer:\s*(.*?)\s*Product Name:/) {
		my $manufacturer_data = $1;
		$manufacturer_data =~ s/^\s+|\s+$//g; # Trim leading/trailing spaces
		$fru_data{'Manufacturer'} = $manufacturer_data;
	}

	# 3. Extract Product Name
	#    Product Name: (data) Serial
	if ($response =~ /Product Name:\s*(.*?)\s*Serial Number:/) {
		my $product_name_data = $1;
		$product_name_data =~ s/^\s+|\s+$//g; # Trim leading/trailing spaces
		$fru_data{'Product Name'} = $product_name_data;
	}

	# 4. Extract Part Number
	#    Part Number: (data) FRU
	if ($response =~ /Part Number:\s*(.*?)\s*FRU File ID:/) {
		my $part_number_data = $1;
		$part_number_data =~ s/^\s+|\s+$//g; # Trim leading/trailing spaces
		$fru_data{'Part Number'} = $part_number_data;
	}

	# add 2 to internal testcases (3 total but 1 is automatically counted)
	count_internal_testcases("EEPROM fields", 2);

	foreach my $field_name (sort keys %fru_data) 
	{
		my $field_value = $fru_data{$field_name};

		# Convert the field's ASCII value (e.g., "BRCM 4P...") to a sequence of decimal bytes
		my @field_byte_sequence = ascii_to_decimal_bytes($field_value);

		# Search for this byte sequence in the main data array
		my $index = find_byte_sequence(\@saved_eeprom_dump_bytes, \@field_byte_sequence);

		

		if ($index != -1) 
		{
			$logger->(PASS, "$field_name: $field_value found at byte index $index");
		} 
		else 
		{
			if ( $field_value =~ /ERROR/ or $field_value =~ /INVALID/ )
			{
				$logger->(FAIL, "$field_name: $field_value");
			}
			else
			{
				$logger->(FAIL, "$field_value NOT found");
			}
		}
	}
}


sub val_manuf {
	shift;
	my ($response) = @_;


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

