#!/bin/bash
# Run remote test on target board via telnet using expect
expect -c '
spawn telnet 192.168.8.66
expect "login:"
send "admin\r"
expect "Password:"
send "admin\r"
expect "# "
send "cd /tmp/property_test;./perf_test.sh\r"
expect "# "
send "exit\r"
expect eof
'
