; Shared HOME-resident paged PUSH runner. Requires the standard command helper.
draw_push:
    ld a,23
    call command
general_page:
    call execute_page
    ld hl,(0b136h)
    ld (0b116h),hl
    ld hl,(0b138h)
    ld (0b118h),hl
    ld a,24
    call command
    ld a,(0b134h)
    or a
    jr nz,general_page
    ret
execute_page:
    ld (push_sp),sp
    ld a,033h
    out (0f4h),a
    jp 0
push_sp: dw 0
push_resume:
    ld a,030h
    out (0f4h),a
    ret
