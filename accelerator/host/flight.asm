; Megabank flight client, Pasmo syntax, all code/data above ECM workspace.
; Entry returns BC: 0 normal, 1 missing firmware, 2 protocol/timeout.
org 0c000h
start:
    ld (saved_sp),sp
    ld sp,0dff0h
    in a,(0ffh)
    ld (saved_ff),a
    ld a,020h
    call select
    in a,(0fch)
    cp 0c7h
    jp nz,missing
    ld a,021h
    call select
    in a,(0fch)
    cp 1
    jp nz,missing
    ld a,(skip_upload)
    or a
    jr nz,module_loaded
    ld a,1
    call command
    call wait_idle
    jp c,failed
    ld a,024h
    call select
    ld hl,module
    ld de,(module_size)
upload:
    ld a,(hl)
    out (0fch),a
    inc hl
    dec de
    ld a,d
    or e
    jr nz,upload
    ld a,2
    call command
    call wait_idle
    jp c,failed
module_loaded:
    call joystick_init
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
    ld a,02fh
    call select
    in a,(0fch)
    ld hl,palette_generation
    cp (hl)
    call nz,upload_palette
    ld hl,(23672)
    ld (copy_start),hl
    ld a,4
    call command
    ld a,024h
    call select
    ld hl,04000h
    call plane
    ld hl,06000h
    call plane
    ld hl,(23672)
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
    in a,(0fch)
    ld (hl),a
    inc hl
    inc d
    dec e
    jr nz,read_time
    ld bc,0bffeh ; H quits
    in a,(c)
    bit 4,a
    jp z,done
    call controls
    ld a,02dh
    call select
    ld a,e
    out (0fch),a
    ; Timing since previous request, FRAMES is 60Hz on US TS2068.
    ld hl,(23672)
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
    ld b,a
    xor a
    inc b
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
    out (0fch),a
    ld a,3
    call command
    call wait_ready
    jp c,failed
    jp frame_loop
upload_palette:
    ld a,4
    call command
    ld a,025h
    call select
    ld hl,palette
    ld b,64
read_palette:
    in a,(0fch)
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
    in a,(0fch)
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
select:
    out (0fdh),a
    ret
command:
    push af
    ld a,022h
    call select
    pop af
    out (0fch),a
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
    in a,(0fch)
    cp e
    ret z
    cp 3
    jr z,wait_error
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
    ld sp,(saved_sp)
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
