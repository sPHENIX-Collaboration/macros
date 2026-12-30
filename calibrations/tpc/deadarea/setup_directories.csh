#!/bin/tcsh -f

# Create the external working directories needed for TPC
# dead channel calibration and establish symbolic links
# in the deadarea software directory.
#
# Usage:
#   ./setup_directories.csh /path/to/working/storage
#
# This script does not delete or overwrite existing files,
# directories, or symbolic links.

if ( $#argv != 1 ) then
    echo "Usage: $0 <storage_directory>"
    exit 1
endif

# Locate the software directory.

set software_dir = `dirname "$0"`
set software_dir = `realpath "$software_dir"`

# Create the requested storage directory.

mkdir -p "$argv[1]"

if ( $status != 0 ) then
    echo "ERROR: Cannot create storage directory."
    exit 1
endif

set storage_dir = `realpath "$argv[1]"`

echo ""
echo "Software directory: $software_dir"
echo "Storage directory:  $storage_dir"
echo ""

# Define the required directory hierarchy.
#
# This list will be expanded as the calibration software
# is organized and its dependencies are established.

set directories = ( \
    onlmon \
    onlmon/csv \
    onlmon/root \
    onlmon/pdf \
    onlmon/monitor_stats \
    DeadAnalysis \
    DeadAnalysis/CDB_Files \
    out \
    err \
    log \
    recalibrate/synthetic_TPCMON \
    recalibrate/workspace \
)

# Create and verify each required directory.

foreach directory ( $directories )

    set destination = "$storage_dir/$directory"

    mkdir -p "$destination"

    if ( $status != 0 ) then
        echo "ERROR: Cannot create $destination"
        exit 1
    endif

    if ( -w "$destination" ) then
        echo "Directory ready: $destination"
    else
        echo "ERROR: Directory is not writable: $destination"
        exit 1
    endif

end

# Define the top-level symbolic links.
#
# Subdirectories are accessible through these links
# and do not require individual symbolic links.

set links = ( \
    onlmon \
    DeadAnalysis \
    out \
    err \
    log \
    recalibrate/synthetic_TPCMON \
    recalibrate/workspace \
)

# Establish symbolic links without replacing existing files.

foreach link ( $links )

    set source = "$storage_dir/$link"
    set target = "$software_dir/$link"

    # No symbolic link is needed for local storage.

    if ( "$storage_dir" == "$software_dir" ) then
        echo "Local directory: $target"
        continue
    endif

    if ( -l "$target" ) then

        set existing = `realpath "$target"`

        if ( "$existing" == "$source" ) then
            echo "Link already correct: $target"
        else
            echo "ERROR: Conflicting symbolic link: $target"
            echo "  Existing destination: $existing"
            echo "  Requested destination: $source"
            exit 1
        endif

    else if ( -e "$target" ) then

        echo "ERROR: Existing file or directory: $target"
        exit 1

    else

        ln -s "$source" "$target"

        if ( $status != 0 ) then
            echo "ERROR: Cannot create symbolic link: $target"
            exit 1
        endif

        echo "Created link: $target -> $source"

    endif

end

echo ""
echo "Directory setup completed successfully."
echo ""

exit 0
