setenv bootargs 'console=ttyS0,115200 root=/dev/mmcblk0p2 rw init=/linuxrc'
fatload mmc 0:1 0x80008000 uImage
fatload mmc 0:1 0x80f00000 am335x-boneblack.dtb
bootm 0x80008000 - 0x80f00000
