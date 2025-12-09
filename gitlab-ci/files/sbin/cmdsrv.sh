#!/bin/sh

PORT="${1:-6969}"

echo "Starting command server on port $PORT..."

while true; do
    socat -v TCP-LISTEN:${PORT},reuseaddr,fork EXEC:/bin/sh,pty,stderr,setsid
done

