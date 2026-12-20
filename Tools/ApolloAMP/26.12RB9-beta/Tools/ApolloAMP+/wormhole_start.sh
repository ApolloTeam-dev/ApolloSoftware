#!/usr/bin/env bash

# Directories (relative to the directory where the script is started)
DONE="./done"

# Check interval in seconds
INTERVAL=1

# MPEG-1 video settings
VIDEO_BITRATE="2500k"
MAX_BITRATE="3000k"

# Verify FFmpeg is installed
if ! command -v ffmpeg >/dev/null 2>&1; then
    echo "ERROR: ffmpeg is not installed."
    exit 1
fi

# Create the done directory if it does not exist
if [[ ! -d "$DONE" ]]; then
    echo "Creating directory $DONE"
    if ! mkdir -p -- "$DONE"; then
        echo "ERROR: Could not create directory $DONE."
        exit 1
    fi
fi

# Discover output/input directories named WIDTHxHEIGHT
get_output_dirs() {
    find . -mindepth 1 -maxdepth 1 -type d \
        -regextype posix-extended \
        -regex './[0-9]+x[0-9]+' \
        -print0
}

# Create default resolution directories if none exist at startup
mapfile -d '' -t output_dirs < <(get_output_dirs)

if (( ${#output_dirs[@]} == 0 )); then
    echo "No resolution directories found. Creating defaults..."

    for dir in "640x360" "720x405" "848x480"; do
        if mkdir -p -- "$dir"; then
            echo "  Created ./$dir"
        else
            echo "ERROR: Could not create ./$dir"
            exit 1
        fi
    done
fi

# Track files already processed during this run
declare -A processed

# Track files currently being processed
declare -A processing

echo "Watching resolution directories for incoming videos..."
echo "Each video will be converted only to the resolution of its directory."
echo "Press Ctrl+C to stop."

while true; do

    # Scan each resolution directory separately
    while IFS= read -r -d '' output_dir; do

        while IFS= read -r -d '' file; do

            # Skip files already processed or currently being processed
            [[ ${processed["$file"]+yes} ]] && continue
            [[ ${processing["$file"]+yes} ]] && continue

            # Ignore MPEG output files
            case "${file##*/}" in
                *.[mM][pP][gG]|*.[mM][pP][eE][gG])
                    continue
                    ;;
            esac

            # Wait until the file size and modification time remain stable
            previous=""
            stable_count=0

            while (( stable_count < 3 )); do
                if [[ ! -f "$file" ]]; then
                    break
                fi

                current=$(stat -c '%s:%Y' -- "$file" 2>/dev/null) || break

                if [[ "$current" == "$previous" ]]; then
                    ((stable_count++))
                else
                    stable_count=0
                    previous="$current"
                fi

                sleep 1
            done

            # File may have disappeared while being copied
            [[ -f "$file" ]] || continue

            # Mark it as currently being processed
            processing["$file"]=1

            filename=$(basename -- "$file")
            name="${filename%.*}"

            # Determine target resolution from the directory
            resolution="${output_dir#./}"
            width="${resolution%%x*}"
            height="${resolution#*x}"

            output_file="$output_dir/${name}_${resolution}.mpg"

            echo
            echo "Processing: $filename"
            echo "  Input directory: $output_dir"
            echo "  Target resolution: $resolution"
            echo "  Creating $output_file"

            # Convert only to this directory's resolution
            if ffmpeg -hide_banner -loglevel warning -n \
                -i "$file" \
                -map 0:v:0 -map '0:a:0?' \
                -vf "scale=${width}:${height}:force_original_aspect_ratio=decrease,pad=${width}:${height}:(ow-iw)/2:(oh-ih)/2,setsar=1,fps=25,format=yuv444p" \
                -c:v mpeg1video \
                -b:v "$VIDEO_BITRATE" \
                -maxrate "$MAX_BITRATE" \
                -bufsize 1835k \
                -c:a mp2 -b:a 192k -ar 44100 \
                -f mpeg "$output_file"; then

                echo "  ${resolution} conversion completed."

                # Move original to done after successful conversion
                destination="$DONE/$filename"

                if [[ -e "$destination" ]]; then
                    echo "  ERROR: $destination already exists."
                    echo "  Original remains in $output_dir."
                elif mv -- "$file" "$destination"; then
                    echo "  Original moved to $destination"
                    processed["$file"]=1
                else
                    echo "  ERROR: Could not move original to $DONE."
                fi

            else
                echo "  ERROR: ${resolution} conversion failed for $filename"
                echo "  Original remains in $output_dir."
            fi

            # Allow retry on a later scan if conversion or move failed
            unset 'processing[$file]'

            echo "Finished: $filename"

        done < <(
            find "$output_dir" -mindepth 1 -maxdepth 1 -type f \
                ! -iname '*.mpg' \
                ! -iname '*.mpeg' \
                -print0
        )

    done < <(get_output_dirs)

    sleep "$INTERVAL"
done
