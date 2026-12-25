set pagination off
set confirm off
break crc16_ccitt_false
run
bt
info args
next
print crc
continue
quit
