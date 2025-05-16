package TestValidations;

use strict;
use warnings;
use Data::Dumper;

# --- These will be set by the test runner ---
our $ts;
our $logfh;
our $logger;

use constant PASS => 1;
use constant FAIL => 0;

sub val_i2c_addr 
{
	shift; # drop package name
    my ($response, $expected) = @_;
    my $rc;

    # Parse I2C addresses from response
    my %found_i2c_map;
    while ( $response =~ /Found device at address (\d+)/g )
    {
        $found_i2c_map{$1} = 1;
    }

    if ($found_i2c_map{$expected})
	{
		$logger->(1, "found I2C address '$expected'");
        $rc = 1;
    } 
	else 
	{
        my $found_list = join(", ", sort keys %found_i2c_map) || "none";
		$logger->(0, "I2C address '$expected' not found. Devices found: '$found_list'");
        $rc = 0;
    }

    return $rc;
}

sub val_i2c_cnt
{
	shift; # drop package name
    my ($response, $expected) = @_;
    my $rc;

    # Parse I2C addresses from response
    my @found_i2c = ($response =~ /Found device at address (\d+)/g);
    my $found = scalar @found_i2c;

    # Parse I2C addresses from response
    my %found_i2c_map;
    while ( $response =~ /Found device at address (\d+)/g)
    {
        $found_i2c_map{$1} = 1;
    }

    if ($found >= $expected) 
	{
		$logger->(1, "found $found I2C devices (minimum expected $expected)");
        # print "$ts [PASS] found $found I2C devices (minimum expected $expected)\n";
        # print $logfh "$ts [PASS] found $found I2C devices (minimum expected $expected)\n";
        $rc = 1;
    } 
	else 
	{
        my $found_list = join(", ", sort keys %found_i2c_map) || "none";
		$logger->(0, "only $found I2C devices found, expected at least $expected. Found addresses: $found_list");
        # print "$ts [FAIL] only $found I2C devices found, expected at least $expected. Found addresses: $found_list\n";
        # print $logfh "$ts [FAIL] only $found I2C devices found, expected at least $expected. Found addresses: $found_list\n";
        $rc = 0;
    }

    return $rc;
}

sub val_scan {
    shift;  # drop package name if invoked as Class::method
    my ($response, $expected) = @_;

    if ($response =~ /shift register \d+: (\w{8})/) {
        my $value = $1;

        if (uc($value) eq "FFFFFFFF") {
            $logger->(FAIL, "Scan chain shift register is all 1s (FFFFFFFF)");
            return FAIL;
        } else {
            $logger->(PASS, "Scan chain shift register is valid: $value");
            return PASS;
        }
    } else {
        $logger->(FAIL, "Could not extract shift register value from response");
        return FAIL;
    }
}

1;  # End of package

