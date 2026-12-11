from pathlib import Path
p=Path('host/picocart_client.asm');s=p.read_text();a=s.index('saved_hsr: db');s=s[:a]+'''cart_entry:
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
''' +s[a:];p.write_text(s)
