set pagination off
set confirm off
target remote :1234
break sensor_task
continue
bt
info registers
quit
