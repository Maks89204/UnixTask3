#!/bin/bash

echo "=== Starting myinit test ==="

pkill -f myinit 2>/dev/null
sleep 1

cat > /tmp/myinit.conf << EOF
/home/maks/my_project/test1 /dev/null /tmp/test1.out
/home/maks/my_project/test2 /dev/null /tmp/test2.out
/home/maks/my_project/test3 /dev/null /tmp/test3.out
EOF

echo "1. Starting myinit..."
./myinit /tmp/myinit.conf &
sleep 2

echo "2. Checking running processes (should see 3 sleep processes):"
ps aux | grep -E "sleep" | grep -v grep

echo "3. Killing one sleep process..."
SLEEP_PID=$(ps aux | grep "sleep 30" | grep -v grep | head -n 1 | awk '{print $2}')
if [ ! -z "$SLEEP_PID" ]; then
    kill $SLEEP_PID
    sleep 2
    echo "Processes after kill (should still be 3 sleep processes):"
    ps aux | grep -E "sleep" | grep -v grep
fi

echo "4. Sending SIGHUP to myinit..."
MYINIT_PID=$(pgrep -f "./myinit")
if [ ! -z "$MYINIT_PID" ]; then
    kill -HUP $MYINIT_PID
    sleep 2
    echo "Processes after SIGHUP:"
    ps aux | grep -E "sleep" | grep -v grep
fi

echo "5. Log file content:"
cat /tmp/myinit.log

echo "=== Test completed ==="
