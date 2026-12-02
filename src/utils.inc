; ==============================================================================
;  utils.inc  -  Helpers: random numbers, keyboard and sound
;  Part of RUSH HOUR - CITY TAXI  (main file: RUSHHOUR.asm)
; ==============================================================================
;
;  WHAT THIS FILE DOES
;    Small general helpers that the rest of the game uses.
;
;  KEY IDEAS
;    * Random numbers: a "linear congruential generator" (LCG)
;          seed = seed * 25173 + 13849          (the result wraps at 65536)
;      The start value comes from the BIOS clock (INT 1Ah), so every game
;      is different. Random(n) = remainder of a division by n = 0 .. n-1.
;    * Keyboard: INT 16h, AH = 00h waits for a key (AH = scan code,
;      AL = ASCII). AH = 01h only looks (ZF = 1: no key waiting).
;    * Sound: the PC speaker is driven by channel 2 of the timer chip (PIT).
;        port 43h = PIT command, port 42h = channel 2 divisor (low, then high)
;        port 61h bits 0 and 1 = speaker on / off
;      frequency = 1193180 / divisor
;
;  PROCEDURES
;    SeedRandom  seed = BIOS clock ticks since midnight
;    Random      BX = n  ->  AX = random number 0 .. n-1
;    WaitKey     waits for a key  ->  AL = ASCII, AH = scan code
;    FlushKeys   throws away keys that are still waiting in the buffer
;    PlayTone    short beep on the PC speaker, BX = PIT divisor
; ==============================================================================

; ------------------------------------------------------------------------------
; SeedRandom
;   Purpose : start the random numbers from the clock, so every game differs
;   Input   : none
;   Output  : none (all registers kept). seed is set.
; ------------------------------------------------------------------------------
SeedRandom proc
    push ax
    push cx
    push dx
    mov ah, 00h
    int 1Ah                 ; BIOS: CX:DX = clock ticks since midnight
    xor dx, cx              ; mix both halves
    or dx, 1                ; make sure the seed is odd (never 0)
    mov seed, dx
    pop dx
    pop cx
    pop ax
    ret
SeedRandom endp

; ------------------------------------------------------------------------------
; Random
;   Purpose : a random number
;   Input   : BX = n (how many possible values)
;   Output  : AX = random number 0 .. n-1
;   How     : seed = seed * 25173 + 13849. The high byte of the seed is more
;             random than the low byte, so the two bytes are swapped before
;             the division. The remainder of AX / n is 0 .. n-1.
; ------------------------------------------------------------------------------
Random proc
    push dx
    mov ax, seed
    mov dx, 25173
    mul dx                  ; DX:AX = seed * 25173 (we keep the low word AX)
    add ax, 13849
    mov seed, ax
    xchg ah, al             ; swap the bytes: the better byte goes low
    xor dx, dx              ; DX:AX / BX -> DX must be 0
    div bx                  ; DX = remainder = 0 .. n-1
    mov ax, dx
    pop dx
    ret
Random endp

; ------------------------------------------------------------------------------
; WaitKey
;   Purpose : wait until a key is pressed
;   Input   : none
;   Output  : AL = ASCII code, AH = scan code
; ------------------------------------------------------------------------------
WaitKey proc
    mov ah, 00h             ; BIOS: wait for a key and take it
    int 16h
    ret
WaitKey endp

; ------------------------------------------------------------------------------
; FlushKeys
;   Purpose : throw away keys that are still waiting in the keyboard buffer
;             (so an old key press does not choose something by mistake)
;   Input   : none
;   Output  : none (all registers kept)
; ------------------------------------------------------------------------------
FlushKeys proc
    push ax
fk_loop:
    mov ah, 01h             ; BIOS: is a key waiting?
    int 16h
    jz fk_done              ; ZF = 1: buffer empty
    mov ah, 00h             ; take the key and forget it
    int 16h
    jmp fk_loop
fk_done:
    pop ax
    ret
FlushKeys endp

; ------------------------------------------------------------------------------
; PlayTone
;   Purpose : a short beep on the PC speaker (only when the sound is on)
;   Input   : BX = PIT divisor (frequency = 1193180 / BX), see TONE_xxx
;   Output  : none (all registers kept)
;   Steps   : 1. program PIT channel 2 with the divisor
;             2. switch the speaker on, wait 50 ms, switch it off
; ------------------------------------------------------------------------------
PlayTone proc
    push ax
    push cx
    push dx
    cmp soundOn, 0
    je pt_done              ; sound is off (key M)

    ; ---- 1. program the timer ----
    mov al, 0B6h            ; PIT command: channel 2, low + high byte, square wave
    out 43h, al
    mov ax, bx
    out 42h, al             ; divisor low byte
    mov al, ah
    out 42h, al             ; divisor high byte

    ; ---- 2. speaker on, wait, speaker off ----
    in al, 61h
    or al, 03h              ; bits 0 and 1 = 1: speaker on
    out 61h, al
    mov ah, 86h             ; BIOS wait CX:DX microseconds: let it sound
    mov cx, 0
    mov dx, TONE_US
    int 15h
    in al, 61h
    and al, 0FCh            ; bits 0 and 1 = 0: speaker off
    out 61h, al
pt_done:
    pop dx
    pop cx
    pop ax
    ret
PlayTone endp
