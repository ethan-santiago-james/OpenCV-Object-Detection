#!/bin/bash

# CSV file path
CSV_FILE="C:\Users\ethru\results1.csv"

# Initialize counter (starts from 2 since we skip header)
counter=1

# Read the CSV, skipping the first line
tail -n +2 "$CSV_FILE" | while IFS= read -r line
do
    # Extract the last field (comma-separated)
    last_value=$(echo "$line" | awk -F',' '{print $NF}')

    # Remove leading/trailing whitespace
    last_value=$(echo "$last_value" | xargs)

    # Run ffmpeg command
    ffmpeg -i "$last_value" "output_${counter}.gif"

    echo "$line"

    # Increment counter
    counter=$((counter + 1))
done