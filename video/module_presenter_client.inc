; Shared runner for trusted APC-supplied pages, separate from legacy command 11.
mp_render:
    ld (0b184h),a
    ld hl,push_sp
    ld (0b186h),hl
    ld a,19
    call mp_compute
mp_draw_loop:
    ld a,26
    call command
    call execute_page
    ld hl,(0b136h)
    ld (0b116h),hl
    ld hl,(0b138h)
    ld (0b118h),hl
    ld a,27
    call command
    ld a,(0b17fh)
    or a
    jr nz,mp_draw_done
    ld a,20
    call mp_compute
    jr mp_draw_loop
mp_draw_done:
    ld a,21
mp_compute:
    ld (0b181h),a
    ld a,12
    call command
    ld a,13
    jp command
