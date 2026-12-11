; General MBP uploader. Runs at C000, payload at HOME 8000..BFFF.
; Patches module_length only; code is independent of the algorithm.
; Return BC: 0 success, 1 missing device, 2 bad length, 3 timeout, 4 rejected.
org 0c000h
entry:
 ld (saved_sp),sp
 ld sp,0dff0h
 xor a
 ld (rejected),a
 in a,(0f4h)
 ld (saved_hsr),a
 in a,(0ffh)
 ld (saved_ff),a
 ld hl,(module_length)
 ld a,h
 or l
 jp z,bad_length
 ld a,h
 cp 040h
 jp c,length_ok
 jp nz,bad_length
 ld a,l
 or a
 jp nz,bad_length
length_ok:
IFDEF PICOCART
 ld a,(saved_hsr)
 and 0cfh
 ld (home_hsr),a
 or 030h
 out (0f4h),a
 ld a,(saved_ff)
 and 07fh
 out (0ffh),a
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
 jp absent
hello_ok:
 ld a,(0b101h)
 cp 1
 jp nz,absent
 ld a,(0b111h)
 ld (request),a
 ld a,1
 call pc_command
 jp c,failed
 ld hl,08000h
 ld (source),hl
 ld hl,(module_length)
 ld (remaining),hl
pc_chunk:
 ld hl,(remaining)
 ld a,h
 cp 8
 jr c,chunk_selected
 ld hl,2048
chunk_selected:
 ld (chunk_length),hl
 ld a,(home_hsr)
 out (0f4h),a
 ld hl,(source)
 ld de,0d000h
 ld bc,(chunk_length)
 ldir
 ld (source),hl
 ld a,(home_hsr)
 or 030h
 out (0f4h),a
 ld hl,0d000h
 ld de,08000h
 ld bc,(chunk_length)
 ldir
 ld hl,(chunk_length)
 ld (0b114h),hl
 ld a,5
 call pc_command
 jp c,failed
 ld hl,(remaining)
 ld de,(chunk_length)
 or a
 sbc hl,de
 ld (remaining),hl
 ld a,h
 or l
 jp nz,pc_chunk
 ld a,2
 call pc_command
 jp c,failed
ELSE
 ld a,020h
 out (0fdh),a
 in a,(0fch)
 cp 0c7h
 jp nz,absent
 ld a,021h
 out (0fdh),a
 in a,(0fch)
 cp 1
 jp nz,absent
 ld a,1
 call mb_command
 jp c,failed
 ld a,024h
 out (0fdh),a
 ld hl,08000h
 ld de,(module_length)
mb_bytes:
 ld a,(hl)
 out (0fch),a
 inc hl
 dec de
 ld a,d
 or e
 jr nz,mb_bytes
 ld a,2
 call mb_command
 jp c,failed
ENDIF
 ld bc,0
 jp finish
failed:
 ld bc,3
 ld a,(rejected)
 or a
 jr z,finish
 ld bc,4
 jr finish
absent:
 ld bc,1
 jr finish
bad_length:
 ld bc,2
finish:
 ld a,(saved_hsr)
 out (0f4h),a
 ld a,(saved_ff)
 out (0ffh),a
 ld sp,(saved_sp)
 ret
IFDEF PICOCART
pc_command:
 ld (0b110h),a
 ld a,(request)
 inc a
 ld (request),a
 ld (0b111h),a
 ld bc,0
pc_wait:
 ld a,(request)
 ld d,a
 ld a,(0b104h)
 cp d
 jr nz,pc_advance
 ld a,(0b102h)
 cp 3
 jr z,reject
 or a
 ret
pc_advance:
 dec bc
 ld a,b
 or c
 jr nz,pc_wait
 scf
 ret
ELSE
mb_command:
 push af
 ld a,022h
 out (0fdh),a
 pop af
 out (0fch),a
 ld bc,0
mb_wait:
 in a,(0fch)
 cp 3
 jr z,reject
 or a
 ret z
 dec bc
 ld a,b
 or c
 jr nz,mb_wait
 scf
 ret
ENDIF
reject:
 ld a,1
 ld (rejected),a
 scf
 ret
saved_sp: dw 0
saved_hsr: db 0
saved_ff: db 0
home_hsr: db 0
request: db 0
rejected: db 0
source: dw 0
remaining: dw 0
chunk_length: dw 0
module_length: dw 0
hello: db "MBSTART!"
end
