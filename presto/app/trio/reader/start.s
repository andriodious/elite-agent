.text
.global _start
_start:
 ldr sp,=0x17000
 ldr r0,=__bss_start
 ldr r1,=__bss_end__
 mov r2,#0
again:
 cmp r0,r1
 strlo r2,[r0],#4
 blo again
 bl run
 swi 0x11
