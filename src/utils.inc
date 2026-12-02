; ==============================================================================
;  utils.inc  -  Helpers: random numbers, keyboard and sound effects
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
;    * Sound effects are tunes: tables of (divisor, milliseconds) words in
;      data.inc. PlayTune walks through a table with LODSW.
;
;  PROCEDURES
;    SeedRandom  seed = BIOS clock ticks since midnight
;    Random      BX = n  ->  AX = random number 0 .. n-1
;    WaitKey     waits for a key  ->  AL = ASCII, AH = scan code
;    FlushKeys   throws away keys that are still waiting in the buffer
;    PlayTone    short beep on the PC speaker, BX = PIT divisor
;    PlayNote    one note, BX = PIT divisor (0 = rest), AX = milliseconds
;    PlayTune    a sound effect, SI = table of notes
; ==============================================================================

; ------------------------------------------------------------------------------
; SeedRandom
;   Purpose : start the random numbers from the clock, so every game differs
;   Input   : none
;   Output  : none (all registers kept). seed is set.
;   Note    : INT 1Ah / AH = 00h returns the BIOS tick counter (about 18.2
;             ticks per second since midnight), different every time we start.
; ------------------------------------------------------------------------------
SeedRandom proc
    push ax                 ; save AX, CX, DX (we change them below)
    push cx
    push dx
    mov ah, 00h             ; function 00h = "read the tick counter"
    int 1Ah                 ; BIOS: CX:DX = clock ticks since midnight
    xor dx, cx              ; mix both halves
    or dx, 1                ; make sure the seed is odd (never 0)
    mov seed, dx            ; store it: Random starts from this number
    pop dx                  ; restore in reverse order (stack = LIFO)
    pop cx
    pop ax
    ret                     ; back to the caller
SeedRandom endp

; ------------------------------------------------------------------------------
; Random
;   Purpose : a random number
;   Input   : BX = n (how many possible values)
;   Output  : AX = random number 0 .. n-1
;   How     : seed = seed * 25173 + 13849. The high byte of the seed is more
;             random than the low byte, so the two bytes are swapped before
;             the division. The remainder of AX / n is 0 .. n-1.
;   Note    : DIV BX divides the 32-bit number DX:AX by BX:
;               AX = quotient, DX = remainder.
;             DX must be 0 first, otherwise the quotient is too big for AX
;             and the CPU raises a "divide overflow" error.
; ------------------------------------------------------------------------------
Random proc
    push dx                 ; DX is changed by MUL and DIV: save it
    mov ax, seed            ; AX = the last random number
    mov dx, 25173           ; the LCG multiplier
    mul dx                  ; DX:AX = seed * 25173 (we keep the low word AX)
    add ax, 13849           ; + the LCG increment (overflow just wraps around)
    mov seed, ax            ; this is the new seed for next time
    xchg ah, al             ; swap the bytes: the better byte goes low
    xor dx, dx              ; DX:AX / BX -> DX must be 0
    div bx                  ; DX = remainder = 0 .. n-1
    mov ax, dx              ; return the remainder in AX
    pop dx                  ; give the caller its DX back
    ret
Random endp

; ------------------------------------------------------------------------------
; WaitKey
;   Purpose : wait until a key is pressed
;   Input   : none
;   Output  : AL = ASCII code, AH = scan code
;   Note    : arrow keys have no ASCII code: then AL = 0 and only the scan
;             code in AH tells which arrow it was (SC_UP, SC_DOWN ...).
; ------------------------------------------------------------------------------
WaitKey proc
    mov ah, 00h             ; BIOS: wait for a key and take it
    int 16h                 ; keyboard interrupt -> AL = ASCII, AH = scan code
    ret                     ; AX is the result, so it is NOT saved/restored
WaitKey endp

; ------------------------------------------------------------------------------
; FlushKeys
;   Purpose : throw away keys that are still waiting in the keyboard buffer
;             (so an old key press does not choose something by mistake)
;   Input   : none
;   Output  : none (all registers kept)
;   Note    : AH = 01h only LOOKS at the buffer (it does not wait).
;             It reports the answer in the Zero Flag: ZF = 1 means "empty".
; ------------------------------------------------------------------------------
FlushKeys proc
    push ax                 ; INT 16h changes AX: save it
fk_loop:
    mov ah, 01h             ; BIOS: is a key waiting?
    int 16h
    jz fk_done              ; ZF = 1: buffer empty
    mov ah, 00h             ; take the key and forget it
    int 16h
    jmp fk_loop             ; and look again, until the buffer is empty
fk_done:
    pop ax                  ; restore AX
    ret
FlushKeys endp

; ------------------------------------------------------------------------------
; PlayTone
;   Purpose : a short beep on the PC speaker (only when the sound is on)
;   Input   : BX = PIT divisor (frequency = 1193180 / BX), see NOTE_xxx
;   Output  : none (all registers kept)
;   Calls   : PlayNote
;   How     : one note of TONE_MS (50) milliseconds
;   Used by : the M key (sound on / off) for a single "beep"
; ------------------------------------------------------------------------------
PlayTone proc
    push ax                 ; we use AX for the length: save it
    mov ax, TONE_MS         ; AX = length in milliseconds
    call PlayNote           ; BX (the pitch) is passed through unchanged
    pop ax                  ; restore AX
    ret
PlayTone endp

; ------------------------------------------------------------------------------
; PlayNote
;   Purpose : one note of any length on the PC speaker (only when the sound is on)
;   Input   : BX = PIT divisor (frequency = 1193180 / BX), 0 = a rest (silence)
;             AX = length in milliseconds
;   Output  : none (all registers kept)
;   Steps   : 1. length: microseconds = ms * 1000 (MUL gives a 32-bit DX:AX,
;                INT 15h wants it in CX:DX)
;             2. program PIT channel 2 with the divisor (not for a rest)
;             3. switch the speaker on, wait, switch it off
;   Note    : How does the PC make a sound?
;             The timer chip (PIT, Programmable Interval Timer) counts down
;             from the divisor 1193180 times a second. Channel 2 is wired to
;             the speaker and makes a square wave:
;                 frequency = 1193180 / divisor
;             e.g. divisor 2280 -> 1193180 / 2280 = 523 Hz = the note C5.
;             A BIGGER divisor gives a LOWER note.
;             Port 61h bit 0 lets the timer reach the speaker (gate) and
;             bit 1 switches the speaker on. Both 1 = sound, both 0 = silence.
; ------------------------------------------------------------------------------
PlayNote proc
    push ax                 ; save every register we touch
    push bx
    push cx
    push dx
    cmp soundOn, 0
    je nt_done              ; sound is off (key M)

    ; ---- 1. the length in microseconds ----
    mov dx, US_PER_MS       ; DX = 1000
    mul dx                  ; DX:AX = ms * 1000 (can be more than 65535)
    mov cx, dx              ; CX = high word  \  CX:DX = microseconds
    mov dx, ax              ; DX = low word   /  for INT 15h below
    cmp bx, 0
    je nt_wait              ; divisor 0 = a rest: only wait, no sound

    ; ---- 2. program the timer ----
    mov al, 0B6h            ; PIT command: channel 2, low + high byte, square wave
    out 43h, al             ; send the command to the timer's command port
    mov ax, bx              ; AX = the divisor (16 bits)
    out 42h, al             ; divisor low byte
    mov al, ah              ; OUT can only send AL, so move the high byte there
    out 42h, al             ; divisor high byte

    ; ---- 3. speaker on, wait, speaker off ----
    in al, 61h              ; read the speaker control port
    or al, 03h              ; bits 0 and 1 = 1: speaker on
    out 61h, al             ; write it back -> the note starts
nt_wait:
    mov ah, 86h             ; BIOS wait CX:DX microseconds: let it sound
    int 15h                 ; the CPU waits here for the length of the note
    in al, 61h              ; read the speaker control port again
    and al, 0FCh            ; bits 0 and 1 = 0: speaker off
    out 61h, al             ; write it back -> silence
nt_done:
    pop dx                  ; restore in reverse order
    pop cx
    pop bx
    pop ax
    ret
PlayNote endp

; ------------------------------------------------------------------------------
; PlayTune
;   Purpose : play a little tune (a sound effect) from a table in data.inc
;   Input   : SI = address of the tune: pairs of words
;                  dw divisor, milliseconds      (divisor 0 = a rest)
;             and at the end  dw 0, 0  (length 0 = end of the tune)
;   Output  : none (all registers kept)
;   Calls   : PlayNote
;   How     : LODSW reads the word at DS:SI into AX and moves SI on by 2,
;             so two LODSW give one note: the divisor, then the length.
;   Note    : LODSW is a STRING instruction. It moves forward because the
;             direction flag was cleared with CLD at the start of main.
;             Example: tunePick = G5 for 50 ms, then C6 for 80 ms, then end.
;             Keeping the sounds as DATA (tables) means a new sound effect
;             needs no new code, only a new table.
; ------------------------------------------------------------------------------
PlayTune proc
    push ax                 ; save the registers we change
    push bx
    push si                 ; SI moves through the table: give the caller the old SI back
tu_next:
    lodsw                   ; AX = divisor
    mov bx, ax              ; PlayNote wants the divisor in BX
    lodsw                   ; AX = length in ms
    cmp ax, 0
    je tu_done              ; length 0: end of the tune
    call PlayNote           ; play this note (BX = pitch, AX = length)
    jmp tu_next             ; and go on with the next note
tu_done:
    pop si                  ; restore in reverse order
    pop bx
    pop ax
    ret
PlayTune endp
