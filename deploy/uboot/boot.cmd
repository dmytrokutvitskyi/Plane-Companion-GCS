setenv companion_slot A
if test -n "${bootslot}"; then
  setenv companion_slot ${bootslot}
fi
setenv bootargs "console=ttyAMA0 companion.slot=${companion_slot} root=/dev/vda2 rw"
load ${devtype} ${devnum}:${distro_bootpart} ${kernel_addr_r} Image
load ${devtype} ${devnum}:${distro_bootpart} ${fdt_addr_r} companion.dtb
booti ${kernel_addr_r} - ${fdt_addr_r}
