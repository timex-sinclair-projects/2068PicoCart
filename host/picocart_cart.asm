org 08000h
include "build/picocart-client.inc"
db 2,2
dw boot
db 0cfh,1,0,0
boot:
 di
 ld sp,0dff0h
 ld a,030h
 out (0f4h),a
 xor a
 out (0ffh),a
 ld hl,client_data
 ld de,0c000h
 ld bc,client_length
 ldir
 jp cart_entry
client_data:
 incbin "build/picocart-client.bin"
 defs 0b1f0h-$,0
 db "MBPC"
 defs 0c000h-$,0
end
