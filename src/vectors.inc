; ==============================================================================
;  vectors.inc  -  Our own interrupt: INT 60h draws one character
;  Part of RUSH HOUR - CITY TAXI  (main file: RUSHHOUR.asm)
; ==============================================================================
;
;  WHAT THIS FILE DOES
;    Installs our own interrupt handler. From then on PutChar draws every
;    character with "int 60h", the same way programs call the BIOS (INT 10h).
;    The old entry is saved first and written back before the game exits.
;
;  KEY IDEAS
;    * The 8086 keeps a table of 256 interrupt vectors at address 0000:0000,
;      the Interrupt Vector Table (IVT). Entry n is 4 bytes at address n * 4:
;          [offset of the handler (word)] [segment of the handler (word)]
;      Entry 60h is at 60h * 4 = 180h  ->  0000:0180h.
;    * INT n  : pushes FLAGS, CS and IP, clears IF, jumps to the address in
;               entry n.
;    * IRET   : pops IP, CS and FLAGS again, so the caller simply continues.
;    * Interrupts 60h..66h are left free for user programs.
;    * CLI / STI around the change: no interrupt may use a half-written entry.
;    * SetIntVector gets its parameters ON THE STACK (all other procedures
;      use registers). It reads them with BP and removes them with RET 6.
;
;  PROCEDURES
;    InstallGameInt  saves the old INT 60h vector, installs ours, tests it
;    RemoveGameInt   writes the old INT 60h vector back (called before exit)
;    SetIntVector    writes one entry of the table - parameters ON THE STACK
;    GameIntHandler  the interrupt handler: character AL, colour AH at DH,DL
; ==============================================================================

; ------------------------------------------------------------------------------
; InstallGameInt
;   Purpose : make INT 60h point to GameIntHandler
;   Input   : none
;   Output  : none (all registers kept). intReady = 1 when INT 60h works.
;   Calls   : SetIntVector
;   Steps   : 1. read the old vector of entry 60h and keep it
;             2. SetIntVector(60h, CS, offset GameIntHandler)
;             3. test it: draw an 'R' with INT 60h and read it back from video
;                memory. If it is not there (an emulator that ignores the
;                table), intReady stays 0 and PutChar calls the handler
;                without INT instead.
; ------------------------------------------------------------------------------
InstallGameInt proc
    push ax                 ; save the registers we use
    push bx
    push dx
    push es

    ; ---- 1. read the old vector straight from the table (0000:0180h) ----
    mov ax, IVT_SEG
    mov es, ax              ; ES = 0000h, the segment of the table
    mov bx, GAME_VEC        ; BX = 180h, offset of entry 60h
    mov ax, es:[bx]         ; first word = offset of the old handler
    mov oldIntOfs, ax
    mov ax, es:[bx+2]       ; second word = segment of the old handler
    mov oldIntSeg, ax

    ; ---- 2. SetIntVector(GAME_INT, CS, offset GameIntHandler) ----
    mov ax, GAME_INT        ; AX = 60h (PUSH needs a register, not a number)
    push ax                 ; parameter 1: interrupt number
    push cs                 ; parameter 2: segment (our code segment)
    mov ax, offset GameIntHandler
    push ax                 ; parameter 3: offset
    call SetIntVector       ; it removes the 3 parameters itself (RET 6)

    ; ---- 3. test: draw a marker with INT 60h, read it back ----
    mov ax, VIDEO_SEG       ; ES = B800h = text video memory
    mov es, ax              ; (a segment register is loaded through AX)
    mov bx, LAST_CELL       ; bottom-right corner of the screen
    mov word ptr es:[bx], 0720h  ; blank it first (' ' in grey)
    mov dx, 184Fh           ; DH = row 24, DL = column 79
    mov ax, 0752h           ; AL = 'R', AH = grey
    int 60h                 ; our handler should write it
    cmp word ptr es:[bx], 0752h
    jne igi_done            ; nothing arrived: keep intReady = 0
    mov intReady, 1         ; it works: PutChar may use INT 60h
igi_done:
    mov word ptr es:[bx], 0720h  ; remove the marker again

    pop es                  ; restore the registers (reverse order)
    pop dx
    pop bx
    pop ax
    ret
InstallGameInt endp

; ------------------------------------------------------------------------------
; RemoveGameInt
;   Purpose : write the saved old vector back into entry 60h, so no other
;             program jumps into our code after the game has ended
;   Input   : none
;   Output  : none (all registers kept)
;   Calls   : SetIntVector
; ------------------------------------------------------------------------------
RemoveGameInt proc
    push ax                 ; AX is used to push the parameters
    mov intReady, 0         ; PutChar stops using INT 60h
    mov ax, GAME_INT        ; AX = 60h
    push ax                 ; parameter 1: interrupt number
    mov ax, oldIntSeg
    push ax                 ; parameter 2: the old segment
    mov ax, oldIntOfs
    push ax                 ; parameter 3: the old offset
    call SetIntVector       ; writes the entry and removes the 3 parameters
    pop ax                  ; restore AX
    ret
RemoveGameInt endp

; ------------------------------------------------------------------------------
; SetIntVector
;   Purpose : write one entry of the interrupt vector table
;   Input   : 3 parameters ON THE STACK, pushed by the caller in this order:
;               interrupt number, handler segment, handler offset
;   Output  : none (all registers kept). RET 6 also removes the parameters.
;
;   After "push bp" and "mov bp, sp" the stack looks like this:
;       [bp+8] = interrupt number       (pushed first)
;       [bp+6] = handler segment
;       [bp+4] = handler offset         (pushed last)
;       [bp+2] = return address         (pushed by CALL)
;       [bp+0] = the caller's BP        (pushed by us)
;   BP stays fixed, so the parameters can be found even after more PUSHes.
; ------------------------------------------------------------------------------
SetIntVector proc
    push bp                 ; keep the caller's BP
    mov bp, sp              ; BP = fixed point to reach the parameters
    push ax                 ; save the registers we use
    push bx
    push es

    mov ax, IVT_SEG
    mov es, ax              ; ES = 0000h, the segment of the table
    mov bx, [bp+8]          ; BX = interrupt number ...
    shl bx, 1
    shl bx, 1               ; ... * 4 (two shifts left) = address of its entry
    cli                     ; no interrupt may use a half-written entry
    mov ax, [bp+4]          ; AX = handler offset (parameter 3)
    mov es:[bx], ax         ; first word: offset
    mov ax, [bp+6]          ; AX = handler segment (parameter 2)
    mov es:[bx+2], ax       ; second word: segment
    sti                     ; interrupts allowed again

    pop es                  ; restore in reverse order
    pop bx
    pop ax
    pop bp                  ; the caller's BP back
    ret 6                   ; return AND remove the 3 parameters (3 words = 6 bytes)
SetIntVector endp

; ------------------------------------------------------------------------------
; GameIntHandler  -  the INT 60h handler
;   Purpose : write one character straight into video memory
;   Input   : AL = character, AH = colour, DH = row, DL = column
;   Output  : none (every register kept)
;   How     : INT pushed FLAGS, CS and IP on the way in; IRET pops all
;             three on the way out. A handler must keep every register,
;             because the caller does not expect any change.
; ------------------------------------------------------------------------------
GameIntHandler proc
    push di                 ; a handler must keep every register
    push es
    call CalcVidOfs         ; DI = (row * 80 + col) * 2
    push ax                 ; keep character + colour while AX loads ES
    mov ax, VIDEO_SEG       ; ES = B800h = text video memory
    mov es, ax
    pop ax                  ; AL = character, AH = colour again
    mov es:[di], ax         ; character + colour in one word
    pop es                  ; restore in reverse order
    pop di
    iret                   ; back to the caller: pops IP, CS and FLAGS
GameIntHandler endp
