; ==============================================================================
;  screen.inc  -  Text screen output: characters, strings, numbers, boxes
;  Part of RUSH HOUR - CITY TAXI  (main file: RUSHHOUR.asm)
; ==============================================================================
;
;  WHAT THIS FILE DOES
;    Everything that appears on the screen goes through these routines.
;    They write straight into the text-mode video memory instead of calling
;    the BIOS for every character, which is much faster.
;
;  KEY IDEAS
;    * Text video memory starts at segment B800h (VIDEO_SEG).
;    * The screen has 80 x 25 cells. Every cell is 2 bytes:
;          [ASCII code][colour]          -> 4000 bytes for the whole screen
;    * Offset of a cell = (row * 80 + column) * 2              (CalcVidOfs)
;    * STOSW stores AX at ES:[DI] and adds 2 to DI. With REP in front it is
;      repeated CX times (ClearScreen, FillChars).
;    * LODSB loads the byte at DS:[SI] into AL and adds 1 to SI (PrintStr).
;    * PrintNum divides by 10 again and again. That gives the digits from
;      the last one to the first one; the stack turns them round again.
;
;  PROCEDURES
;    InitScreen     80x25 colour text mode, 16 background colours, no cursor
;    LoadGameFont   on a VGA card: characters 80h..A6h become game pictures
;    SetGamePalette on a VGA card: our own 16 colours
;    ClearScreen    fills all 80 x 25 cells with blanks in colour BL
;    CalcVidOfs     DH = row, DL = col  ->  DI = (row * 80 + col) * 2
;    PutChar        character AL in colour AH at DH,DL (through our INT 60h)
;    FillChars      CL copies of character AL in colour AH, from DH,DL on
;    PrintStr       0-terminated text SI at DH,DL in colour BL
;    PrintNum       signed number AX at DH,DL in colour BL, field width CL
;    PrintCentered  text SI on row DH, centred in columns AL .. AL+AH-1
;    PrintLines     a block of lines from DH,DL on ('#' lines = headings)
;    StrLen         CX = length of the 0-terminated text at SI
;    StrCopy        copies the 0-terminated text SI to DI
;    DrawTitleBar   blue bar on row 0 with the text SI in the middle
;    DrawFrame      double-line box at DH,DL, inside CH rows x CL columns
; ==============================================================================

; ------------------------------------------------------------------------------
; InitScreen
;   Purpose : prepare the screen: 80x25 colour text mode, 16 background
;             colours, hidden cursor, game pictures and colours (on a VGA card)
;   Input   : none
;   Output  : none (all registers kept)
;   Calls   : LoadGameFont
; ------------------------------------------------------------------------------
InitScreen proc
    push ax                 ; save the registers we use
    push bx
    push cx

    mov ax, 0003h           ; INT 10h, AH = 00h: set video mode,
    int 10h                 ;   AL = 03h: text 80 x 25, 16 colours
    mov ax, 1003h           ; INT 10h, AX = 1003h: blinking on / off
    mov bx, 0               ;   BL = 0: blinking off -> 16 background colours
    int 10h
    mov ah, 01h             ; INT 10h, AH = 01h: set the cursor shape
    mov cx, 2607h           ;   bit 5 of CH set = cursor invisible
    int 10h
    call LoadGameFont       ; pictures and colours, if there is a VGA card

    pop cx                  ; restore the registers (reverse order)
    pop bx
    pop ax
    ret
InitScreen endp

; ------------------------------------------------------------------------------
; LoadGameFont
;   Purpose : on a VGA card, give the game its own pictures and colours:
;             characters 80h..A6h become cabs, cars, trees, coins, fuel
;             pumps, passengers, targets, lane lines, roofs and walls
;   Input   : none
;   Output  : none (all registers kept). On VGA: vgaOn = 1, and the blocks
;             taxiCh1 .. targetCh2 and tileCh1 / tileCh2 / tileAttr (entries
;             0..4), cabAttr1 and cabAttr2 now use the new pictures.
;   Calls   : SetGamePalette
;   How     : a VGA card has its own BIOS at C000:0000, which starts with
;             the bytes 55h AAh. emu8086 has no VGA BIOS there, so in
;             emu8086 everything keeps its plain character look.
;   Note    : a character on the screen is drawn from a FONT: 16 rows of 8
;             pixels (16 bytes, one bit = one pixel). We replace 39
;             characters the game never prints with our own pixel pictures.
; ------------------------------------------------------------------------------
LoadGameFont proc
    push ax                 ; save the registers we use
    push bx
    push cx
    push dx
    push si
    push di
    push bp
    push es

    ; ---- 1. is there a VGA BIOS? ----
    mov ax, 0C000h          ; ES:BX = C000:0000, where a VGA BIOS starts
    mov es, ax
    xor bx, bx              ; BX = 0
    cmp word ptr es:[bx], 0AA55h    ; bytes 55h AAh (a word is stored low byte first)
    je lgf_vga
    jmp lgf_done            ; no VGA BIOS: keep the plain characters
lgf_vga:
    mov vgaOn, 1            ; remember it (BuildLooks needs to know)

    ; ---- 2. load our 39 characters into the VGA font ----
    mov ax, ds
    mov es, ax              ; ES:BP = our pictures (gameFont)
    mov bp, offset gameFont
    mov ax, 1100h           ; INT 10h, AX = 1100h: load user font characters
    mov bh, 16              ;   16 bytes (pixel lines) per character
    mov bl, 0               ;   font block 0
    mov cx, FONT_COUNT      ;   39 characters ...
    mov dx, FONT_FIRST      ;   ... starting at character 80h
    int 10h
    call SetGamePalette     ; our 16 colours (ES = DS here)

    ; ---- 3. cabs, cars, passengers and targets use the pictures ----
    mov si, offset vgaChars ; copy the 20 VGA characters ...
    mov di, offset taxiCh1  ; ... over the block taxiCh1 .. targetCh2
    mov cx, VGA_CHARS
    rep movsb               ; copy CX bytes from DS:SI to ES:DI
    mov cabAttr1, A_SPRITE_YELLOW   ; colours that suit the pictures
    mov cabAttr2, A_SPRITE_RED

    ; ---- 4. so do the tiles 0..4 (road, building, tree, bonus, fuel) ----
    mov si, offset vgaTileCh1   ; 3 tables of 5 bytes, one after the other:
    mov di, offset tileCh1      ; SI simply runs on from one to the next
    mov cx, TILE_CODES
    rep movsb
    mov di, offset tileCh2
    mov cx, TILE_CODES
    rep movsb
    mov di, offset tileAttr
    mov cx, TILE_CODES
    rep movsb

lgf_done:
    pop es                  ; restore the registers (reverse order)
    pop bp
    pop di
    pop si
    pop dx
    pop cx
    pop bx
    pop ax
    ret
LoadGameFont endp

; ------------------------------------------------------------------------------
; SetGamePalette
;   Purpose : VGA only: change the 16 colours of the text screen to our own
;             (asphalt grey, brick, sand, leaf green, taxi yellow ...)
;   Input   : ES = DS (the tables palRegs and gamePalette)
;   Output  : none (all registers kept)
;   How     : a colour number (0..15) goes through a PALETTE REGISTER to a
;             COLOUR REGISTER that holds its red, green and blue (0..63).
;             1. AX = 1002h: palette register i -> colour register i
;             2. AX = 1012h: load colour registers 0..15 from gamePalette
;             Setting the video mode again (at exit) brings the normal
;             colours back.
; ------------------------------------------------------------------------------
SetGamePalette proc
    push ax                 ; save the registers we use
    push bx
    push cx
    push dx
    mov ax, 1002h           ; INT 10h, AX = 1002h: set all palette registers
    mov dx, offset palRegs  ;   ES:DX = 16 registers + the border colour
    int 10h
    mov ax, 1012h           ; INT 10h, AX = 1012h: set a block of colour registers
    mov bx, 0               ;   from register 0 ...
    mov cx, 16              ;   ... 16 registers
    mov dx, offset gamePalette  ; ES:DX = 16 x (red, green, blue)
    int 10h
    pop dx                  ; restore in reverse order
    pop cx
    pop bx
    pop ax
    ret
SetGamePalette endp

; ------------------------------------------------------------------------------
; ClearScreen
;   Purpose : fill all 80 x 25 cells with blanks
;   Input   : BL = colour
;   Output  : none (all registers kept)
;   Note    : ONE instruction (REP STOSW) fills the whole screen: it writes
;             AX to ES:DI 2000 times and moves DI on by 2 each time.
; ------------------------------------------------------------------------------
ClearScreen proc
    push ax                 ; save the registers we use
    push cx
    push di
    push es
    mov ax, VIDEO_SEG       ; ES:DI = first cell of the screen
    mov es, ax
    xor di, di              ; DI = 0 (top-left corner)
    mov al, ' '             ; AX = a blank (AL) in colour BL (AH)
    mov ah, bl
    mov cx, 2000            ; 80 x 25 = 2000 cells
    rep stosw               ; write AX to ES:[DI], DI + 2, 2000 times
    pop es                  ; restore in reverse order
    pop di
    pop cx
    pop ax
    ret
ClearScreen endp

; ------------------------------------------------------------------------------
; CalcVidOfs
;   Purpose : turn a screen position into its offset in video memory
;   Input   : DH = row (0..24), DL = column (0..79)
;   Output  : DI = (row * 80 + column) * 2
;   Example : row 2, column 5 -> (2 * 80 + 5) * 2 = 330
; ------------------------------------------------------------------------------
CalcVidOfs proc
    push ax                 ; save the registers we use
    push bx
    mov al, dh              ; AL = row
    mov bl, 80              ; BL = 80 cells per row
    mul bl                  ; AX = AL * BL = row * 80   (8-bit MUL)
    mov bl, dl              ; BX = column
    mov bh, 0
    add ax, bx              ; AX = row * 80 + column
    shl ax, 1               ; * 2, because every cell is 2 bytes
    mov di, ax              ; DI = the result
    pop bx                  ; restore in reverse order
    pop ax
    ret
CalcVidOfs endp

; ------------------------------------------------------------------------------
; PutChar
;   Purpose : draw one character
;   Input   : AL = character, AH = colour, DH = row, DL = column
;   Output  : none (all registers kept)
;   How     : the work is done by our own interrupt handler (vectors.inc).
;             If INT 60h could not be installed (intReady = 0), PutChar
;             does by hand what INT does: it pushes FLAGS and CS, and the
;             CALL pushes IP. Then the handler's IRET can return normally.
;   Note    : PUSHF + PUSH CS + CALL builds the same 3 words on the stack
;             as INT does (FLAGS, CS, IP), so IRET works for both ways.
; ------------------------------------------------------------------------------
PutChar proc
    cmp intReady, 1
    jne pch_direct          ; INT 60h not installed: call the handler by hand
    int 60h                 ; our interrupt (GAME_INT) draws the character
    ret
pch_direct:
    pushf                   ; the same stack picture as INT:
    push cs                 ;   FLAGS, CS ...
    call GameIntHandler     ;   ... and IP. IRET takes all three off again.
    ret
PutChar endp

; ------------------------------------------------------------------------------
; FillChars
;   Purpose : draw the same character several times in a row
;   Input   : AL = character, AH = colour, CL = how many, DH,DL = first cell
;   Output  : none (all registers kept)
; ------------------------------------------------------------------------------
FillChars proc
    push cx                 ; save the registers we use
    push di
    push es
    call CalcVidOfs         ; DI = offset of the first cell
    push ax                 ; keep character + colour while AX loads ES
    mov ax, VIDEO_SEG       ; ES = B800h
    mov es, ax
    pop ax                  ; AX = character + colour again
    mov ch, 0               ; CX = CL = number of cells
    rep stosw               ; write AX (character + colour) CX times
    pop es                  ; restore in reverse order
    pop di
    pop cx
    ret
FillChars endp

; ------------------------------------------------------------------------------
; PrintStr
;   Purpose : print a 0-terminated text
;   Input   : SI = text, DH = row, DL = column, BL = colour
;             CL = field width: pads with blanks up to CL characters, so a
;                  longer old text is wiped out (0 = no padding)
;   Output  : none (all registers kept)
;   Note    : a "0-terminated" text ends with a byte 0 (like strings in C).
;             LODSB reads one character, STOSW writes character + colour.
; ------------------------------------------------------------------------------
PrintStr proc
    push ax                 ; save the registers we use
    push cx
    push si
    push di
    push es
    call CalcVidOfs         ; DI = offset of the first cell
    mov ax, VIDEO_SEG
    mov es, ax              ; ES:DI = where the text goes
    mov ah, bl              ; AH = colour of every character
    mov ch, 0               ; CH = characters written so far
pst_char:
    lodsb                   ; AL = next character, SI = SI + 1
    cmp al, 0
    je pst_pad              ; 0 = end of the text
    stosw                   ; character + colour to the screen, DI = DI + 2
    inc ch                  ; one more character written
    jmp pst_char
pst_pad:
    cmp ch, cl              ; field filled up?
    jae pst_done
    mov al, ' '             ; no: one more blank
    stosw
    inc ch
    jmp pst_pad
pst_done:
    pop es                  ; restore in reverse order
    pop di
    pop si
    pop cx
    pop ax
    ret
PrintStr endp

; ------------------------------------------------------------------------------
; PrintNum
;   Purpose : print a signed number, e.g. -15 or 120
;   Input   : AX = number, DH = row, DL = column, BL = colour,
;             CL = field width (see PrintStr)
;   Output  : none (all registers kept)
;   Steps   : 1. a negative number: write '-' and continue with -AX
;             2. divide by 10 until 0 is left; every remainder is one digit
;                (last digit first) and is pushed on the stack
;             3. pop the digits: now they come out first digit first
;             4. print the text that was built in numBuf
;   Example : 120 / 10 = 12 rest 0,  12 / 10 = 1 rest 2,  1 / 10 = 0 rest 1
;             pushed 0, 2, 1  ->  popped 1, 2, 0  ->  "120"
; ------------------------------------------------------------------------------
PrintNum proc
    push ax                 ; save the registers we use
    push bx
    push cx
    push dx
    push si
    mov numPos, dx          ; keep position, colour and width, because
    mov numAttr, bl         ; DX, BX and CX are needed for the division
    mov numWidth, cl
    mov si, offset numBuf   ; the text is built in numBuf

    ; ---- 1. sign ----
    cmp ax, 0
    jge pn_positive         ; JGE = signed compare (JAE would be unsigned)
    mov byte ptr [si], '-'  ; write the minus sign
    inc si
    neg ax                  ; AX = -AX, now positive

    ; ---- 2. digits, last digit first ----
pn_positive:
    xor cx, cx              ; CX = number of digits
    mov bx, 10              ; we divide by 10
pn_divide:
    xor dx, dx              ; DIV BX divides DX:AX, so DX must be 0
    div bx                  ; AX = AX / 10,  DX = remainder = last digit
    push dx                 ; the stack keeps the digit
    inc cx                  ; one digit more
    cmp ax, 0
    jne pn_divide           ; repeat until nothing is left

    ; ---- 3. digits back from the stack, first digit first ----
pn_store:
    pop dx                  ; DL = the next digit 0..9
    add dl, '0'             ; digit 0..9 -> character '0'..'9'
    mov [si], dl            ; into the text buffer
    inc si
    loop pn_store           ; CX = CX - 1, repeat while CX is not 0
    mov byte ptr [si], 0    ; end the text with 0

    ; ---- 4. print it ----
    mov si, offset numBuf   ; the finished text
    mov dx, numPos          ; position, colour and width back
    mov bl, numAttr
    mov cl, numWidth
    call PrintStr
    pop si                  ; restore in reverse order
    pop dx
    pop cx
    pop bx
    pop ax
    ret
PrintNum endp

; ------------------------------------------------------------------------------
; PrintCentered
;   Purpose : print a text in the middle of an area of one row
;   Input   : SI = text, DH = row, BL = colour,
;             AL = first column of the area, AH = width of the area
;   Output  : none (all registers kept)
;   How     : column = AL + (AH - length) / 2
; ------------------------------------------------------------------------------
PrintCentered proc
    push ax                 ; save the registers we use
    push cx
    push dx
    call StrLen             ; CX = length of the text
    mov dl, ah              ; DL = width - length = free space
    sub dl, cl
    shr dl, 1               ; half of it on the left (SHR by 1 = divide by 2)
    add dl, al              ; + start of the area = column of the text
    mov cl, 0               ; no padding
    call PrintStr
    pop dx                  ; restore in reverse order
    pop cx
    pop ax
    ret
PrintCentered endp

; ------------------------------------------------------------------------------
; PrintLines
;   Purpose : print a block of lines, one below the other
;   Input   : SI = block (0-terminated lines, ends with an empty line),
;             DH,DL = position of the first line, BL = colour.
;             A line that starts with '#' is a heading (yellow, no '#').
;   Output  : none (all registers kept)
; ------------------------------------------------------------------------------
PrintLines proc
    push ax                 ; save the registers we use
    push bx
    push cx
    push dx
    push si
    mov bh, bl              ; BH = normal colour (BL changes for headings)
    mov cl, 0               ; no padding
pl_line:
    cmp byte ptr [si], 0    ; an empty line ends the block
    je pl_done
    mov bl, bh              ; normal colour for this line ...
    cmp byte ptr [si], '#'  ; a heading?
    jne pl_print
    inc si                  ; yes: skip the '#' and use the heading colour
    mov bl, A_HEAD
pl_print:
    call PrintStr           ; print this line
pl_skip:
    lodsb                   ; move SI past this line (to the byte after its 0)
    cmp al, 0
    jne pl_skip
    inc dh                  ; the next line goes one row lower
    jmp pl_line
pl_done:
    pop si                  ; restore in reverse order
    pop dx
    pop cx
    pop bx
    pop ax
    ret
PrintLines endp

; ------------------------------------------------------------------------------
; StrLen
;   Purpose : count the characters of a 0-terminated text
;   Input   : SI = text
;   Output  : CX = length (the 0 is not counted)
; ------------------------------------------------------------------------------
StrLen proc
    push ax                 ; LODSB changes AL
    push si                 ; LODSB moves SI: give the caller the old SI back
    xor cx, cx              ; CX = 0 characters so far
sl_loop:
    lodsb                   ; AL = next character
    cmp al, 0
    je sl_done              ; the end of the text
    inc cx                  ; one character more
    jmp sl_loop
sl_done:
    pop si                  ; restore in reverse order
    pop ax
    ret
StrLen endp

; ------------------------------------------------------------------------------
; StrCopy
;   Purpose : copy a 0-terminated text (the 0 is copied too)
;   Input   : SI = source text, DI = destination
;   Output  : DI points to the copied 0, so a second StrCopy appends to it
; ------------------------------------------------------------------------------
StrCopy proc
    push ax                 ; save the registers we use
    push si
scp_loop:
    mov al, [si]            ; one character from the source ...
    mov [di], al            ; ... to the destination
    cmp al, 0
    je scp_done             ; it was the 0: finished (DI stays on it)
    inc si                  ; next source character
    inc di                  ; next destination byte
    jmp scp_loop
scp_done:
    pop si                  ; restore in reverse order
    pop ax
    ret
StrCopy endp

; ------------------------------------------------------------------------------
; DrawTitleBar
;   Purpose : blue bar across row 0 with a text in the middle
;   Input   : SI = text
;   Output  : none (all registers kept)
;   Calls   : FillChars, PrintCentered
; ------------------------------------------------------------------------------
DrawTitleBar proc
    push ax                 ; save the registers we use
    push bx
    push cx
    push dx
    mov dh, 0               ; row 0, from column 0 ...
    mov dl, 0
    mov cl, 80              ; ... 80 blue blanks
    mov al, ' '
    mov ah, A_TITLEBAR
    call FillChars
    mov al, 0               ; text centred across the whole width
    mov ah, 80
    mov bl, A_TITLEBAR      ; the same colour as the bar
    call PrintCentered
    pop dx                  ; restore in reverse order
    pop cx
    pop bx
    pop ax
    ret
DrawTitleBar endp

; ------------------------------------------------------------------------------
; DrawFrame
;   Purpose : draw a double-line box
;   Input   : DH,DL = top-left corner, CH = inner height, CL = inner width,
;             BL = colour. (The box itself is 2 bigger in each direction.)
;   Output  : none (all registers kept)
;   Calls   : PutChar, FillChars
;   Picture :   +======+      top:    corner, CL lines, corner
;               |      |      sides:  CH rows of  |  ...  |
;               +======+      bottom: corner, CL lines, corner
; ------------------------------------------------------------------------------
DrawFrame proc
    push ax                 ; save the registers we use
    push cx
    push dx
    mov frRow, dh           ; keep corner and size: DX and CX change below
    mov frCol, dl
    mov frH, ch
    mov frW, cl
    mov ah, bl              ; AH = colour of every character

    ; ---- top edge ----
    mov al, BOX_TL          ; top-left corner
    call PutChar
    inc dl                  ; one column to the right
    mov al, BOX_HORIZ       ; the double line
    mov cl, frW             ; inner width times
    call FillChars
    add dl, frW             ; jump past the line
    mov al, BOX_TR          ; top-right corner
    call PutChar

    ; ---- left and right edges, one row at a time ----
    mov ch, frH             ; CH = rows still to draw
dfr_side:
    inc dh                  ; the next row down
    mov dl, frCol           ; back to the left side
    mov al, BOX_VERT
    call PutChar            ; left edge
    add dl, frW             ; jump over the inside ...
    inc dl
    call PutChar            ; right edge
    dec ch                  ; one row less to draw
    jnz dfr_side            ; until CH = 0

    ; ---- bottom edge ----
    inc dh                  ; the row below the sides
    mov dl, frCol
    mov al, BOX_BL          ; bottom-left corner
    call PutChar
    inc dl
    mov al, BOX_HORIZ       ; the double line
    mov cl, frW
    call FillChars
    add dl, frW
    mov al, BOX_BR          ; bottom-right corner
    call PutChar
    pop dx                  ; restore in reverse order
    pop cx
    pop ax
    ret
DrawFrame endp
