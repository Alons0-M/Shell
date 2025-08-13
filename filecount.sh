#!/bin/bash

# counts the number of files (not directories) in the current working directory whose 
#names start with a given prefix. 
#The script takes either one argument (the prefix) or none. If one argument is provided, 
#it is the prefix to match. If no arguments are given, it will count all files 
#(excluding directories) in the current directory.

if [ $# -eq 1 ]; then
    #With prefix
    count=$(find . -maxdepth 1 -type f -name "$1*" | wc -l)
else
    #no prefix, count all
    count=$(find . -maxdepth 1 -type f | wc -l)
fi

echo "Number of files found: $count"
sleep 2

#Output: 0 if files founded or 1 if none
if [ "$count" -gt 0 ]; then
    exit 0
else
    exit 1
fi
