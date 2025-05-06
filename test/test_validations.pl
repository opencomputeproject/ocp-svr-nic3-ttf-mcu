package TestValidations;

use strict;
use warnings;
use Data::Dumper;

# --- These will be set by the test runner ---
our $ts;
our $logfh;

sub validate_i2c 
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
        print "$ts [PASS] found I2C address '$expected'\n";
        print $logfh "$ts [PASS] found I2C address '$expected'\n";
        $rc = 1;
    } 
	else 
	{
        my $found_list = join(", ", sort keys %found_i2c_map) || "none";
        print "$ts [FAIL] I2C address '$expected' not found. Found addresses: '$found_list'\n";
        print $logfh "$ts [FAIL] I2C address '$expected' not found. Found addresses: '$found_list'\n";
        $rc = 0;
    }

    return $rc;
}

sub validate_i2c_count 
{
	shift;
    my ($response, $expected) = @_;
    my $rc;

    # Parse I2C addresses from response
    my @found_i2c = ($response =~ /Found device at address (\d+)/g);
    my $found = scalar @found_i2c;
    # Parse I2C addresses from response
    my %found_i2c_map;
    while ( $response =~ /Found device at address (\d+)/g )
    {
        $found_i2c_map{$1} = 1;
    }
	
    if ($found >= $expected) 
	{
        print "$ts [PASS] found $found I2C devices (minimum expected $expected)\n";
        print $logfh "$ts [PASS] found $found I2C devices (minimum expected $expected)\n";
        $rc = 1;
    } 
	else 
	{
        my $found_list = join(", ", sort keys %found_i2c_map) || "none";
        print "$ts [FAIL] only $found I2C devices found, expected at least $expected. Found addresses: $found_list\n";
        print $logfh "$ts [FAIL] only $found I2C devices found, expected at least $expected. Found addresses: $found_list\n";
        $rc = 0;
    }

    return $rc;
}

1;  # End of package

