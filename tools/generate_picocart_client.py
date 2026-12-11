from pathlib import Path
s=Path('host/flight.asm').read_text()
a=s.index('    ld a,(skip_upload)');b=s.index('module_loaded:',a)
s=s[:a]+s[b:]
s=s.replace('start:\n','start:\n    di\n',1)
s=s.replace('    in a,(0ffh)\n    ld (saved_ff),a','''    in a,(0ffh)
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
    ld (request),a''',1)
s=s.replace('in a,(0fch)','call data_read').replace('out (0fch),a','call data_write')
s=s.replace('''    ld hl,04000h
    call plane
    ld hl,06000h
    call plane''','''    ld hl,08000h
    ld de,04000h
    ld bc,6144
    ldir
    ld hl,09800h
    ld de,06000h
    ld bc,6144
    ldir''')
a=s.index('select:\n');b=s.index('wait_idle:',a)
s=s[:a]+'''select:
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
''' +s[b:]
# Copy bitmap and attributes per changed physical scanline span.
old_copy="""    ld hl,08000h
    ld de,04000h
    ld bc,6144
    ldir
    ld hl,09800h
    ld de,06000h
    ld bc,6144
    ldir"""
s=s.replace(old_copy,'    call copy_frame',1)
s=s.replace('select:\n',"""copy_frame:
    ld a,(0b107h)
    and 1
    jr nz,copy_spans
"""+old_copy+"""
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
""",1)
s=s.replace('wait_loop:\n    call data_read','''wait_loop:
    ld a,(request)
    ld d,a
    ld a,(0b104h)
    cp d
    jr nz,wait_advance
    call data_read''')
s=s.replace('    dec bc\n    ld a,b\n    or c\n    jr nz,wait_loop','wait_advance:\n    dec bc\n    ld a,b\n    or c\n    jr nz,wait_loop',1)
s=s.replace('return:\n    ld sp,(saved_sp)', 'return:\n    ld a,(saved_hsr)\n    out (0f4h),a\n    ld sp,(saved_sp)')
s=s.replace('saved_sp: dw 0','saved_hsr: db 0\nselected: db 0\nrequest: db 0\npalette_cursor: dw 0b140h\nhello: db "MBSTART!"\nsaved_sp: dw 0')
s=s.replace('module_loaded:\n    call joystick_init','module_loaded:\n    call private_irq_init\n    call joystick_init')
s=s.replace('ld hl,(23672)','ld hl,(private_ticks)')
s=s.replace('    ld b,a\n    xor a\n    inc b\ncalc_dt:', '    or a\n    jr nz,dt_nonzero\n    inc a\ndt_nonzero:\n    ld b,a\n    xor a\ncalc_dt:')
s=s.replace('return:\n    ld a,(saved_hsr)', 'return:\n    di\n    ld a,(saved_hsr)')
s=s.replace('    ld sp,(saved_sp)\n    ret', '    ld sp,(saved_sp)\n    call private_irq_restore\n    ret',1)
s=s.replace('saved_hsr: db 0', """private_irq_init:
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
saved_hsr: db 0""")
# Negotiate compiled PUSH streams only with firmware advertising them.
s=s.replace('    call private_irq_init\n    call joystick_init',"""    call private_irq_init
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
display_configured:""",1)
s=s.replace('copy_frame:\n',"""copy_frame:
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
""",1)
# Queue next render before drawing the published immutable stream.
a=s.index('    call controls\n',s.index('frame_loop:'))
b=s.index('    ld a,3\n    call command\n    call wait_ready',a)
inputs=s[a:b]
end=s.index('    jp frame_loop',b)+len('    jp frame_loop')
s=s[:a]+"""    ld a,(0b107h)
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
"""+inputs+"""    ret
"""+s[end:]
s=s.replace('frame_loop:\n',"""frame_loop:
    ld a,(0b107h)
    and 2
    jr z,copy_now
    call prepare_inputs
    ld a,9
    call command
copy_now:
""",1)
Path('host/picocart_client.asm').write_text(s)
