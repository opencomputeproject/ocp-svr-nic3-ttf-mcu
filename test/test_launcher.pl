#!/usr/bin/perl
use strict;
use warnings;
use Data::Dumper;
use lib "$ENV{HOME}/perl5/lib/perl5";
use Text::CharWidth qw(mbswidth);

my $test_dir = ".";
my $test_runner = "./test_runner.pl";
my $config_file;
my $failed = 0;
my $passed = 0;
my $box_width = 64;  # Inner width between borders

# draw a pretty box around test info
sub box_line {
	my ($label, $value) = @_;

	# Pad label to fixed width visually (14 columns)
	my $label_width = 14;
	my $label_pad = $label . ':';
	my $pad_len = $label_width - mbswidth($label_pad);
	$pad_len = 0 if $pad_len < 0;
	$label_pad .= ' ' x $pad_len;

	my $content = "$label_pad$value";
	my $content_width = mbswidth($content) + 2;
	my $padding = ' ' x ($box_width - $content_width);

	return "║ $content$padding ║\n";
}

# === Require -c <config_file> ===
while (@ARGV) {
    my $arg = shift @ARGV;
    if ($arg eq "-c") {
        $config_file = shift @ARGV or die "❌ Missing config file after -c\n";
    } else {
        die "❌ Unknown argument: $arg\n";
    }
}

die "❌ Must specify config file with -c <config.conf>\n" unless defined $config_file;


# === Read Configuration File ===
my %config;
if (-e $config_file) {
    open(my $cfh, '<', $config_file) or die "❌ Cannot open $config_file: $!";
    while (<$cfh>) {
        next if /^\s*#/;
        next unless /^\s*(\w+)\s*=\s*(\S+)\s*$/;
        $config{$1} = $2;
    }
    close($cfh);
}

my $exit_on_error = $config{ERROR_EXIT} // 0;

# === Scan .test files ===
opendir(my $dh, $test_dir) or die "❌ Cannot open $test_dir: $!";
my @test_files = grep { /\.test$/ && -f "$test_dir/$_" } sort readdir($dh);
closedir($dh);

foreach my $file (@test_files) 
{
    open(my $fh, '<', "$test_dir/$file") or die "❌ Can't open $file: $!";

    my $purpose = "";
    my $card_hint = "";
    my @lines;

    # Skip comment and blank lines, collect first two executable lines
    while (my $line = <$fh>) {
        next if $line =~ /^\s*#/;
        next if $line =~ /^\s*$/;
        push @lines, $line;
        last if @lines == 2;
    }
    close($fh);

    unless (@lines == 2) {
        warn "❌ $file missing two executable lines after comments.\n";
        next;
    }

    my ($line1, $line2) = @lines;

    if ($line1 =~ /test_info\s*\|\s*(.+)/) {
        $purpose = $1;
    } else {
        warn "❌ $file: first executable line must be 'test_info'.\n";
        next;
    }

    if ($line2 =~ /cards\s*\|\s*match\(\)\s*\|\s*(.+)/) {
        $card_hint = $1;
    } else {
        warn "❌ $file: second executable line must be 'cards | match() | ...'.\n";
        next;
    }

    print "\n";



	# print pretty box around test info
	print "╔" . ("═" x $box_width) . "╗\n";
	print box_line("🚀 Test File",  $file);
	print box_line("📘 Purpose",    $purpose);
	print box_line("🔌 Required",   $card_hint);
	print "╚" . ("═" x $box_width) . "╝\n";

	print "   ⛔  Power down board\n";
	print "   ⚠️   \e[1;33m$card_hint\e[0m\n";
	print "   👉  Power up board\n";
	print "   ▶️   Press ⏎ to run $file\n";

    <STDIN>;  # Wait for any key
	print "Starting $file...\n";
	sleep(1);

	# run the testcase
    my $result = system($test_runner, "-f", "$test_dir/$file");
    my $exit_code = $result >> 8;
	$passed++ unless $exit_code;
	$failed++ if $exit_code;

	if ( $exit_code )
	{
        if ($exit_on_error) 
		{
            print "🛑 Exiting $0 prematurely due to ERROR_EXIT set in config file and test failure\n";
            exit($exit_code);
        }
    }
}

if ($failed == 0) {
    print "\n✅  All tests passed\n";
} else {
    print "\n❌  $failed tests failed\n" if $failed > 1;
	print "\n❌  1 test failed\n" if $failed == 1;
}


