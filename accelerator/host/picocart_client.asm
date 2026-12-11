; Megabank flight client, Pasmo syntax, all code/data above ECM workspace.
; Entry returns BC: 0 normal, 1 missing firmware, 2 protocol/timeout.
org 0c000h
start:
    di
    ld (saved_sp),sp
    ld sp,0dff0h
    in a,(0ffh)
    ld (saved_ff),a
    and 07fh
    out (0ffh),a
    in a,(0f4h)
    ld (saved_hsr),a
    or 030h
    out (0f4h),a
    ld hl,hello
    ld de,0b1f8h
    ld bc,8
    ldir
    ld bc,0
hello_wait:
    ld a,(0b100h)
    cp 0c7h
    jr z,hello_ok
    dec bc
    ld a,b
    or c
    jr nz,hello_wait
    jp missing
hello_ok:
    ld a,(0b111h)
    ld (request),a
    ld a,020h
    call select
    call data_read
    cp 0c7h
    jp nz,missing
    ld a,021h
    call select
    call data_read
    cp 1
    jp nz,missing
module_loaded:
    call private_irq_init
    call joystick_init
    ld a,(0b107h)
    and 4
    jr z,display_configured
    ld hl,compiled_sp
    ld (0b116h),hl
    ld a,11
    call command
    call wait_idle
    jp c,failed
display_configured:
    ; First render publishes palette and frame.
    ld a,3
    call command
    call wait_ready
    jp c,failed
    call upload_palette
    ld bc,0bf3bh
    ld a,65
    out (c),a
    ld b,0ffh
    ld a,2
    out (c),a
    ld bc,0bf3bh
    ld a,64
    out (c),a
    ld b,0ffh
    ld a,1
    out (c),a
    ld a,(saved_ff)
    and 0f8h
    or 2
    out (0ffh),a
frame_loop:
    ld a,(0b107h)
    and 2
    jr z,copy_now
    call prepare_inputs
    ld a,9
    call command
copy_now:
    ld a,02fh
    call select
    call data_read
    ld hl,palette_generation
    cp (hl)
    call nz,upload_palette
    ld hl,(private_ticks)
    ld (copy_start),hl
    ld a,4
    call command
    ld a,024h
    call select
    call copy_frame
    ld hl,(private_ticks)
    ld de,(copy_start)
    or a
    sbc hl,de
    ld (copy_ticks),hl
    ; Read RP render duration in microseconds.
    ld hl,render_us
    ld d,028h
    ld e,4
read_time:
    ld a,d
    call select
    call data_read
    ld (hl),a
    inc hl
    inc d
    dec e
    jr nz,read_time
    ld bc,0bffeh ; H quits
    in a,(c)
    bit 4,a
    jp z,done
    ld a,(0b107h)
    and 2
    jr z,serial_render
    call wait_ready
    jp c,failed
    ld a,10
    call command
    jr wait_next_frame
serial_render:
    call prepare_inputs
    ld a,3
    call command
wait_next_frame:
    call wait_ready
    jp c,failed
    jp frame_loop
prepare_inputs:
    call controls
    ld a,02dh
    call select
    ld a,e
    call data_write
    ; Timing since previous request, FRAMES is 60Hz on US TS2068.
    ld hl,(private_ticks)
    ld de,(last_tick)
    ld (last_tick),hl
    or a
    sbc hl,de
    ld a,h
    or a
    jr nz,cap_dt
    ld a,l
    cp 15
    jr nc,cap_dt
    or a
    jr nz,dt_nonzero
    inc a
dt_nonzero:
    ld b,a
    xor a
calc_dt:
    add a,16
    djnz calc_dt
    jr set_dt
cap_dt:
    ld a,240
set_dt:
    ld e,a
    ld a,02eh
    call select
    ld a,e
    call data_write
    ret

upload_palette:
    ld a,4
    call command
    ld a,025h
    call select
    ld hl,palette
    ld b,64
read_palette:
    call data_read
    ld (hl),a
    inc hl
    djnz read_palette
    ld hl,palette
    ld d,0
palette_loop:
    ld bc,0bf3bh
    out (c),d
    ld b,0ffh
    ld a,(hl)
    out (c),a
    inc hl
    inc d
    ld a,d
    cp 64
    jr nz,palette_loop
    ld a,02fh
    call select
    call data_read
    ld (palette_generation),a
    ret
palette_generation: db 0
plane:
    ld c,0fch
    ld d,24
plane_loop:
    ld b,0
    inir
    dec d
    jr nz,plane_loop
    ret
copy_frame:
    ld a,(0b107h)
    and 4
    jr z,copy_memory
    ld (compiled_sp),sp
    ld a,033h
    out (0f4h),a
    jp 0
compiled_sp: dw 0
compiled_return:
    ld a,030h
    out (0f4h),a
    ei
    ret
copy_memory:
    ld a,(0b107h)
    and 1
    jr nz,copy_spans
    ld hl,08000h
    ld de,04000h
    ld bc,6144
    ldir
    ld hl,09800h
    ld de,06000h
    ld bc,6144
    ldir
    ret
copy_spans:
    ld ix,0b200h
    ld hl,08000h
    ld de,04000h
    ld a,192
    ld (rows_left),a
copy_span_row:
    push hl
    push de
    ld c,(ix+1)
    ld b,0
    ld a,c
    or a
    jr z,copy_span_next
    ld a,(ix+0)
    add a,l
    ld l,a
    ld e,a
    push bc
    ldir
    pop bc
    or a
    sbc hl,bc
    ex de,hl
    or a
    sbc hl,bc
    ld a,h
    add a,020h
    ld h,a
    ex de,hl
    ld a,h
    add a,018h
    ld h,a
    ldir
copy_span_next:
    pop de
    pop hl
    ld bc,32
    add hl,bc
    ex de,hl
    add hl,bc
    ex de,hl
    inc ix
    inc ix
    ld a,(rows_left)
    dec a
    ld (rows_left),a
    jp nz,copy_span_row
    ret
rows_left: db 0
select:
    ld (selected),a
    ret
command:
    cp 4
    jr nz,commit
    push hl
    ld hl,0b140h
    ld (palette_cursor),hl
    pop hl
    ret
commit:
    ld (0b110h),a
    ld a,(request)
    inc a
    ld (request),a
    ld (0b111h),a
    ret
data_read:
    push hl
    ld a,(selected)
    cp 025h
    jr nz,read_register
    ld hl,(palette_cursor)
    ld a,(hl)
    inc hl
    ld (palette_cursor),hl
    pop hl
    ret
read_register:
    sub 020h
    ld l,a
    ld h,0b1h
    ld a,(hl)
    pop hl
    ret
data_write:
    push hl
    push af
    ld a,(selected)
    cp 02dh
    ld hl,0b112h
    jr z,write_byte
    inc hl
write_byte:
    pop af
    ld (hl),a
    pop hl
    ret
wait_idle:
    ld e,0
    jr wait
wait_ready:
    ld e,2
wait:
    ld a,022h
    call select
    ; Bounded polling, independent of interrupt counters.
    ld bc,0
    ld hl,16
wait_loop:
    ld a,(request)
    ld d,a
    ld a,(0b104h)
    cp d
    jr nz,wait_advance
    call data_read
    cp e
    ret z
    cp 3
    jr z,wait_error
wait_advance:
    dec bc
    ld a,b
    or c
    jr nz,wait_loop
    dec hl
    ld a,h
    or l
    jr nz,wait_loop
wait_error:
    scf
    ret
controls:
    ld e,0
    ld bc,0dffeh
    in a,(c)
    bit 1,a
    jr nz,no_left
    set 0,e
no_left:
    bit 0,a
    jr nz,no_right
    set 1,e
no_right:
    ld bc,0fbfeh
    in a,(c)
    bit 0,a
    jr nz,no_up
    set 2,e
no_up:
    ld bc,0fdfeh
    in a,(c)
    bit 0,a
    jr nz,no_down
    set 3,e
no_down:
    ld bc,07ffeh
    in a,(c)
    bit 0,a
    jr nz,no_boost
    set 4,e
no_boost:
    call joystick_controls
    ; Optional Kempston-compatible interface. Disabled for floating buses.
    ld a,(use_kempston)
    or a
    ret z
    in a,(01fh)
    and 31
    ld d,a
    and 1
    jr z,kleft
    set 1,e
kleft:
    bit 1,d
    jr z,kdown
    set 0,e
kdown:
    bit 2,d
    jr z,kup
    set 2,e
kup:
    bit 3,d
    jr z,kfire
    set 3,e
kfire:
    bit 4,d
    ret z
    set 4,e
    ret
joystick_init:
    ld a,7
    out (0f5h),a
    ld bc,000f6h
    in a,(c)
    ld (saved_mixer),a
    res 6,a
    out (0f6h),a
    ld a,1
    ld (joystick_active),a
    ret
joystick_controls:
    ld a,14
    out (0f5h),a
    ld a,(joy_select)
    and 3
    ld b,a
    ld c,0f6h
    in a,(c)
    cpl
    ld d,a
    bit 0,d
    jr z,joy_no_forward
    set 3,e
joy_no_forward:
    bit 1,d
    jr z,joy_no_back
    set 2,e
joy_no_back:
    bit 2,d
    jr z,joy_no_left
    set 0,e
joy_no_left:
    bit 3,d
    jr z,joy_no_right
    set 1,e
joy_no_right:
    bit 7,d
    ret z
    set 4,e
    ret
joystick_restore:
    ld a,(joystick_active)
    or a
    ret z
    ld a,7
    out (0f5h),a
    ld a,(saved_mixer)
    out (0f6h),a
    xor a
    ld (joystick_active),a
    ret
missing:
    ld bc,1
    jr return
failed:
    call restore
    ld bc,2
    jr return
done:
    call restore
    ld bc,0
return:
    di
    ld a,(saved_hsr)
    out (0f4h),a
    ld sp,(saved_sp)
    call private_irq_restore
    ret
restore:
    call joystick_restore
    ld bc,0bf3bh
    ld a,64
    out (c),a
    ld b,0ffh
    xor a
    out (c),a
    ld bc,0bf3bh
    ld a,65
    out (c),a
    ld b,0ffh
    xor a
    out (c),a
    ld a,(saved_ff)
    out (0ffh),a
    ret
; ROM service reserves/releases ECM workspace and relocates BASIC safely.
prepare:
    ld a,1
    jr video_mode
cleanup:
    xor a
video_mode:
    push af
    in a,(0f4h)
    ld (old_hsr),a
    or 1
    out (0f4h),a
    in a,(0ffh)
    set 7,a
    out (0ffh),a
    pop af
    call 00e8eh
    in a,(0ffh)
    res 7,a
    out (0ffh),a
    ld a,(old_hsr)
    out (0f4h),a
    ret
old_hsr: db 0
joy_select: db 3
saved_mixer: db 0
joystick_active: db 0
private_irq_init:
    ld a,i
    ld (saved_i),a
    ld hl,0
    ld (private_ticks),hl
    ld (last_tick),hl
    ld a,0c3h
    ld (0d1d1h),a
    ld hl,private_isr
    ld (0d1d2h),hl
    ld hl,0d800h
    ld de,0d801h
    ld bc,256
    ld (hl),0d1h
    ldir
    ld a,0d8h
    ld i,a
    im 2
    ld a,1
    ld (private_irq_active),a
    ei
    ret
private_isr:
    push af
    push hl
    ld hl,(private_ticks)
    inc hl
    ld (private_ticks),hl
    pop hl
    pop af
    ei
    reti
private_irq_restore:
    ld a,(private_irq_active)
    or a
    jr z,restore_iff
    ld a,(saved_i)
    ld i,a
    im 1
    xor a
    ld (private_irq_active),a
restore_iff:
    ld a,(cart_mode)
    or a
    ret nz
    ei
    ret
saved_i: db 0
private_irq_active: db 0
private_ticks: dw 0
cart_mode: db 0
cart_entry:
    di
    ld sp,0d700h ; caller stack must remain separate from start's DFF0 stack
    xor a
    out (0f4h),a
    out (0ffh),a
    ld a,1
    ld (cart_mode),a
    ld a,2
    out (0ffh),a
    call start
    ld a,b
    or c
    jr z,cart_leave
    ld a,2
    out (0feh),a
cart_error_wait:
    ld bc,07ffeh
    in a,(c)
    bit 0,a
    jr nz,cart_error_wait
cart_leave:
    ld a,030h
    out (0f4h),a
    ld a,8
    call command
    di
    xor a
    out (0f4h),a
    out (0ffh),a
    ld bc,0
cart_exit_delay:
    dec bc
    ld a,b
    or c
    jr nz,cart_exit_delay
    jp 0
saved_hsr: db 0
selected: db 0
request: db 0
palette_cursor: dw 0b140h
hello: db "MBSTART!"
saved_sp: dw 0
saved_ff: db 0
last_tick: dw 0
copy_start: dw 0
copy_ticks: dw 0
render_us: defs 4
use_kempston: db 0
palette: defs 64
; This area is overwritten by a separate TSPico CODE block on load.
skip_upload: db 0
module_size: dw 9
module: db "MBP1",010h,020h,1,030h,0ffh
end
