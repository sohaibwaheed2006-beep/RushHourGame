; ==============================================================================
;  hud.inc  -  Side panel: score, time, fuel gauge, target compass, messages
;  Part of RUSH HOUR - CITY TAXI  (main file: RUSHHOUR.asm)
; ==============================================================================
;
;  WHAT THIS FILE DOES
;    Draws the values on the right side of the game screen (the "HUD") and
;    the game over box. The labels were drawn once by DrawGameScreen; here
;    only the values are drawn, each time something changes (hudDirty).
;
;  KEY IDEAS
;    * Fixed field widths (CL for PrintStr / PrintNum): a shorter new value
;      overwrites a longer old one, so nothing has to be cleared first.
;    * Fuel gauge: blocks = (fuel + 9) / 10, so 1..10 fuel is one block,
;      91..100 is ten blocks (rounding up with DIV).
;    * Compass: dx = target x - cab x. dx >= 0 -> East, else West and -dx.
;      The same for y: South / North.
;
;  PROCEDURES
;    DrawHUD             the numbers and texts in the side panel
;    DrawHUD2P           side panel values in a duel
;    PlayerValues        score, trips, fuel and target of the active player (from row DH)
;    DrawFuelBar         10-block gauge plus the number, on row DH
;    DrawCompass         how far the target is, e.g. "12 E   3 S", at row DH, column DL
;    DrawMessage         the current message, or an empty line when it has expired
;    ShowGameOverBanner  game over box over the city, waits for ENTER or ESC
; ==============================================================================

; ------------------------------------------------------------------------------
; DrawHUD
;   Purpose : draw all values of the side panel
;   Input   : none
;   Output  : none (all registers kept)
;   Calls   : DrawHUD2P (duel), PrintNum, PrintStr, DrawFuelBar, DrawCompass,
;             DrawMessage
; ------------------------------------------------------------------------------
DrawHUD proc
    cmp numPlayers, 2
    jne hud_single
    call DrawHUD2P          ; a duel has its own panel
    ret
hud_single:
    push ax                 ; save the registers we use
    push bx
    push cx
    push dx
    push si
    mov bl, A_VALUE         ; normal value colour
    mov cl, 8               ; every value is 8 characters wide
    mov dl, VAL_COL         ; all values start in this column

    ; ---- level and score (score in red when below 0) ----
    mov dh, ROW_LEVEL
    mov al, gameLevel       ; AX = level (a byte, so AH = 0)
    mov ah, 0
    call PrintNum
    mov dh, ROW_SCORE
    mov ax, score           ; AX = score (signed)
    cmp ax, 0
    jge hud_score           ; 0 or more: normal colour
    mov bl, A_WARN          ; below 0: red
hud_score:
    call PrintNum

    ; ---- time ("no limit" in endless mode, red in the last 10 seconds) ----
    mov bl, A_VALUE
    mov dh, ROW_TIME
    cmp gameMode, MODE_ENDLESS
    jne hud_clock
    mov si, offset txtNoClock   ; endless: "no limit"
    call PrintStr
    jmp hud_trips
hud_clock:
    mov ax, timeLeft        ; AX = seconds left
    cmp ax, LOW_TIME
    ja hud_timeOk           ; more than 10 seconds: normal colour
    mov bl, A_WARN          ; last 10 seconds in red
hud_timeOk:
    call PrintNum
    mov bl, A_VALUE         ; back to the normal colour

    ; ---- trips and fuel ----
hud_trips:
    mov dh, ROW_TRIPS
    mov ax, trips           ; AX = trips this shift
    call PrintNum
    mov dh, ROW_FUEL
    call DrawFuelBar        ; the gauge and the number

    ; ---- what to do next, the compass and the message ----
    mov dh, ROW_STATUS
    mov dl, LABEL_COL
    mov cl, MSG_WIDTH       ; the full panel width
    mov si, offset txtFind  ; empty cab: "Pick up a passenger"
    mov bl, A_KEY
    cmp carrying, 0
    je hud_status
    mov si, offset txtDeliver   ; passenger on board: "Drop off at ..."
    mov bl, A_GOOD
hud_status:
    call PrintStr
    mov dh, ROW_COMPASS
    mov dl, VAL_COL
    call DrawCompass        ; e.g. "12 E   3 S"
    call DrawMessage        ; the message line
    pop si                  ; restore in reverse order
    pop dx
    pop cx
    pop bx
    pop ax
    ret
DrawHUD endp

; ------------------------------------------------------------------------------
; DrawHUD2P
;   Purpose : draw the values of the duel side panel
;   Input   : none
;   Output  : none (all registers kept). Player 2 is active afterwards.
;   Calls   : PrintNum, SelectPlayer, PlayerValues, DrawMessage
; ------------------------------------------------------------------------------
DrawHUD2P proc
    push ax                 ; save the registers we use
    push bx
    push cx
    push dx

    ; ---- shared values: time and level ----
    mov dl, VAL_COL         ; values column
    mov cl, 8               ; 8 characters wide
    mov bl, A_VALUE
    mov dh, R2_TIME
    mov ax, timeLeft        ; AX = seconds left
    cmp ax, LOW_TIME
    ja d2p_time
    mov bl, A_WARN          ; last 10 seconds in red
d2p_time:
    call PrintNum
    mov bl, A_VALUE
    mov dh, R2_LEVEL
    mov al, gameLevel       ; AX = level
    mov ah, 0
    call PrintNum

    ; ---- one block of values per player ----
    mov al, 0               ; player 1 active ...
    call SelectPlayer
    mov dh, R2_P1 + 1       ; ... its values start one row below its header
    call PlayerValues
    mov al, 1               ; player 2 active ...
    call SelectPlayer
    mov dh, R2_P2 + 1
    call PlayerValues
    call DrawMessage        ; the message line
    pop dx                  ; restore in reverse order
    pop cx
    pop bx
    pop ax
    ret
DrawHUD2P endp

; ------------------------------------------------------------------------------
; PlayerValues
;   Purpose : duel panel: score, trips, fuel and target of the ACTIVE player
;   Input   : DH = row of the score (the other values on the rows below)
;   Output  : none (all registers kept)
;   Calls   : PrintNum, DrawFuelBar, PrintStr, PutChar, DrawCompass
; ------------------------------------------------------------------------------
PlayerValues proc
    push ax                 ; save the registers we use
    push bx
    push cx
    push dx
    push si
    mov dl, VAL_COL         ; values column
    mov cl, 8               ; 8 characters wide
    mov bl, A_VALUE
    mov ax, score           ; AX = score (signed)
    cmp ax, 0
    jge pv_score
    mov bl, A_WARN          ; score below 0 in red
pv_score:
    call PrintNum
    mov bl, A_VALUE
    inc dh                  ; next row: trips
    mov ax, trips
    call PrintNum
    inc dh                  ; next row: fuel
    call DrawFuelBar
    inc dh                  ; next row: target

    ; ---- last row: "OUT OF FUEL", "find a passenger" or the compass ----
    cmp stalled, 0
    je pv_go
    mov si, offset txtStallShrt ; "OUT OF FUEL" in red
    mov bl, A_WARN
    jmp pv_text
pv_go:
    cmp carrying, 0
    jne pv_compass          ; a passenger on board: show the compass
    mov si, offset txtFindShort ; "find a passenger"
    mov bl, A_KEY
pv_text:
    mov cl, 20              ; 20 characters wide (wipes an old compass)
    call PrintStr
    jmp pv_done
pv_compass:
    mov al, SYM_TARGET1     ; this player's own target symbol ...
    mov ah, destAttr
    call PutChar
    inc dl
    mov al, SYM_TARGET2
    call PutChar
    inc dl
    mov al, ' '             ; one blank
    mov ah, A_SCREEN
    call PutChar
    inc dl
    call DrawCompass        ; ... and how far away it is
pv_done:
    pop si                  ; restore in reverse order
    pop dx
    pop cx
    pop bx
    pop ax
    ret
PlayerValues endp

; ------------------------------------------------------------------------------
; DrawFuelBar
;   Purpose : the fuel gauge: 10 blocks and the number, e.g. "######....  60"
;   Input   : DH = row (the gauge starts in column VAL_COL)
;   Output  : none (all registers kept)
;   Calls   : PutChar, PrintNum
;   Example : fuel 55 -> (55 + 9) / 10 = 6 filled blocks, 4 empty ones
; ------------------------------------------------------------------------------
DrawFuelBar proc
    push ax                 ; save the registers we use
    push bx
    push cx
    push dx
    mov al, fuelLeft        ; filled blocks = (fuel + 9) / 10
    mov ah, 0
    add ax, 9
    mov bl, 10
    div bl                  ; 8-bit DIV: AL = AX / BL, AH = remainder
    mov cl, al              ; CL = filled blocks
    mov ah, A_GOOD          ; green ...
    cmp fuelLeft, LOW_FUEL
    ja dfb_start
    mov ah, A_WARN          ; ... or red when the tank is low
dfb_start:
    mov dl, VAL_COL         ; the gauge starts here
    mov ch, 0               ; CH = block number 0..9
dfb_block:
    mov al, SYM_GAUGE_FULL  ; a filled block ...
    cmp ch, cl
    jb dfb_put
    mov al, SYM_GAUGE_EMPTY ; ... or an empty one
dfb_put:
    call PutChar
    inc dl                  ; next column
    inc ch                  ; next block
    cmp ch, 10
    jb dfb_block            ; until all 10 blocks are drawn
    inc dl                  ; one blank, then the number
    mov al, fuelLeft        ; AX = fuel (a byte)
    mov ah, 0
    mov bl, A_VALUE
    mov cl, 4               ; 4 characters wide
    call PrintNum
    pop dx                  ; restore in reverse order
    pop cx
    pop bx
    pop ax
    ret
DrawFuelBar endp

; ------------------------------------------------------------------------------
; DrawCompass
;   Purpose : how far the target is, e.g. "12 E   3 S" (12 east, 3 south)
;   Input   : DH = row, DL = column
;   Output  : none (all registers kept). An empty field when not carrying.
;   Calls   : PrintStr, PrintNum, PutChar
;   How     : MOV does not change the flags, so JGE still tests the SUB
; ------------------------------------------------------------------------------
DrawCompass proc
    push ax                 ; save the registers we use
    push bx
    push cx
    push dx
    push si
    mov si, offset txtBlank ; clear the field first (18 blanks)
    mov bl, A_VALUE
    mov cl, 18
    call PrintStr
    cmp carrying, 0
    je dc_done              ; no passenger: no target

    ; ---- east or west? ----
    mov cl, 3               ; numbers 3 characters wide
    mov al, dstX
    sub al, taxiX           ; AL = dx (signed)
    mov ch, 'E'
    jge dc_x                ; dx >= 0: east
    neg al                  ; dx < 0: west, and the distance is -dx
    mov ch, 'W'
dc_x:
    mov ah, 0               ; AX = the distance
    call PrintNum
    add dl, 3               ; after the number ...
    mov al, ch              ; ... the letter E or W
    mov ah, A_HEAD
    call PutChar

    ; ---- south or north? ----
    add dl, 3               ; a gap
    mov al, dstY
    sub al, taxiY           ; AL = dy (y grows downwards: + = south)
    mov ch, 'S'
    jge dc_y                ; dy >= 0: south
    neg al                  ; dy < 0: north, and the distance is -dy
    mov ch, 'N'
dc_y:
    mov ah, 0               ; AX = the distance
    call PrintNum
    add dl, 3               ; after the number ...
    mov al, ch              ; ... the letter S or N
    mov ah, A_HEAD
    call PutChar
dc_done:
    pop si                  ; restore in reverse order
    pop dx
    pop cx
    pop bx
    pop ax
    ret
DrawCompass endp

; ------------------------------------------------------------------------------
; DrawMessage
;   Purpose : the message line: the current message, or blanks when it has
;             expired. In a duel the message starts with a "P1" / "P2" tag.
;   Input   : none (reads msgPtr, msgAttr, msgTime, msgOwner, msgRow)
;   Output  : none (all registers kept)
;   Calls   : PutChar, PrintStr
; ------------------------------------------------------------------------------
DrawMessage proc
    push ax                 ; save the registers we use
    push bx
    push cx
    push dx
    push si
    mov dh, msgRow          ; the message row (differs in a duel)
    mov dl, LABEL_COL
    mov cl, MSG_WIDTH       ; the full width: wipes an old, longer text
    cmp msgTime, 0
    je dm_blank             ; expired: wipe the line
    cmp numPlayers, 2
    jne dm_text             ; single player: no tag
    mov al, 'P'             ; duel: "P1" / "P2" in that player's cab colour
    mov ah, A_TAXI_YELLOW
    cmp msgOwner, 0
    je dm_tag
    mov ah, A_TAXI_RED
dm_tag:
    call PutChar
    inc dl
    mov al, '1'             ; '1' + 0 = '1', '1' + 1 = '2'
    add al, msgOwner
    call PutChar
    inc dl
    mov cl, MSG_WIDTH - 2   ; 2 characters less room for the text
dm_text:
    mov si, msgPtr          ; SI = the message text
    mov bl, msgAttr         ; BL = its colour
    call PrintStr
    jmp dm_done
dm_blank:
    mov si, offset txtBlank ; an empty text, padded with blanks
    mov bl, A_SCREEN
    call PrintStr
dm_done:
    pop si                  ; restore in reverse order
    pop dx
    pop cx
    pop bx
    pop ax
    ret
DrawMessage endp

; ------------------------------------------------------------------------------
; ShowGameOverBanner
;   Purpose : a red "GAME OVER" box over the city with the reason (and in a
;             duel the winner), then wait for ENTER or ESC
;   Input   : none (reads gameOver)
;   Output  : none (all registers kept)
;   Calls   : PlayTune, FillChars, DrawFrame, PrintCentered, GetReasonText,
;             MakeWinnerText, FlushKeys, WaitKey
; ------------------------------------------------------------------------------
ShowGameOverBanner proc
    push ax                 ; save the registers we use
    push bx
    push cx
    push dx
    push si
    mov si, offset tuneGameOver ; a sad falling tune
    call PlayTune

    ; ---- red background: 5 rows of 30 blanks from row 9, column 8 ----
    mov cx, 5               ; CX = 5 rows
    mov dh, 9               ; first row
gob_fill:
    push cx                 ; CX is the loop counter, FillChars needs CL
    mov dl, 8               ; column 8
    mov cl, 30              ; 30 blanks
    mov al, ' '
    mov ah, A_OVER          ; in the game over colour
    call FillChars
    pop cx                  ; the loop counter again
    inc dh                  ; next row
    loop gob_fill

    ; ---- the frame and the texts ----
    mov dh, 8               ; frame corner: row 8, column 7
    mov dl, 7
    mov ch, 5               ; inside: 5 rows x 30 columns
    mov cl, 30
    mov bl, A_OVER
    call DrawFrame
    mov al, 8               ; centre the texts inside columns 8..37
    mov ah, 30
    mov si, offset txtGameOver  ; "G A M E   O V E R"
    mov dh, 10
    call PrintCentered
    call GetReasonText      ; SI = why the game ended
    mov dh, 11
    call PrintCentered
    cmp numPlayers, 2       ; duel: who won?
    jne gob_enter
    call MakeWinnerText     ; winBuf = "<name> WINS!" or "IT IS A DRAW!"
    mov si, offset winBuf
    mov dh, 12
    mov bl, A_OVER_WIN      ; the winner in a brighter colour
    call PrintCentered
    mov bl, A_OVER          ; back to the box colour
gob_enter:
    mov si, offset txtPressEnt  ; "press ENTER to continue"
    mov dh, 13
    call PrintCentered

    ; ---- wait for ENTER or ESC ----
    call FlushKeys          ; forget keys pressed during the game
gob_key:
    call WaitKey
    cmp al, K_ENTER
    je gob_done             ; ENTER: continue
    cmp al, K_ESC
    jne gob_key             ; any other key: keep waiting
gob_done:
    pop si                  ; restore in reverse order
    pop dx
    pop cx
    pop bx
    pop ax
    ret
ShowGameOverBanner endp
