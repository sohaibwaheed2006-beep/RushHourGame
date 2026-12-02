; ==============================================================================
;  render.inc  -  Drawing the city: map tiles, cabs, cars, passengers, targets
;  Part of RUSH HOUR - CITY TAXI  (main file: RUSHHOUR.asm)
; ==============================================================================
;
;  WHAT THIS FILE DOES
;    Draws the game screen. The whole city is drawn once (DrawBoard). After
;    that only the cells that change are repainted (RedrawCell), which keeps
;    the game fast.
;
;  KEY IDEAS
;    * A map cell is 2 characters wide on the screen:
;          screen row    = BOARD_ROW + y
;          screen column = BOARD_COL + 2 * x                   (DrawCellAt)
;    * Drawing order = layers: map tile first, then target, passenger,
;      traffic car and the cab last, so the cab is always on top.
;    * Look-up tables: the tile code is used as an index into tileCh1,
;      tileCh2 and tileAttr, so there is no CMP chain per tile.
;    * DrawBoard writes the tiles with STOSW (ES = video memory) because it
;      goes through all 400 cells; single cells use DrawCellAt.
;
;  PROCEDURES
;    DrawGameScreen  everything on the game screen that never changes
;    DrawPanel2P     fixed parts of the side panel in a duel
;    PlayerLabels    player header (cab + PLAYER n + name) and labels, from row DH
;    PanelSeparator  horizontal line across the side panel on row DH
;    DrawLegend      what every symbol on the map means
;    LegendItem      2-char symbol (AL, CL in colour AH) + text SI at DH,DL
;    DrawBoard       draws all 400 map tiles, then everything that moves on top
;    DrawEntities    targets, passengers, traffic and the cabs (cabs on top)
;    RedrawCell      repaints only cell BL,BH (tile + whatever stands on it)
;    RedrawTargets   repaints the target cell of every player who carries someone
;    TargetAttr      AH = colour of a target -> the colour to draw it with right now
;    DrawTaxiCell    draws the active cab facing its current direction
;    DrawOtherTaxi   duel: draws the cab of the player that is not active
;    DrawCellAt      map cell BL,BH <- characters AL, CL in colour AH
; ==============================================================================

; ------------------------------------------------------------------------------
; DrawGameScreen
;   Purpose : draw the parts of the game screen that never change: title,
;             frames, labels, cab name, mode, legend and the key help
;   Input   : none
;   Output  : none (all registers kept)
;   Calls   : ClearScreen, DrawTitleBar, DrawFrame, DrawPanel2P,
;             PanelSeparator, PrintStr, GetTaxiName, GetModeName, DrawLegend,
;             FillChars, PrintCentered
; ------------------------------------------------------------------------------
DrawGameScreen proc
    push ax
    push bx
    push cx
    push dx
    push si
    mov bl, A_SCREEN
    call ClearScreen
    mov si, offset txtTitleBar
    call DrawTitleBar

    ; ---- frame around the city and around the side panel ----
    mov dh, BOARD_ROW - 1   ; the city frame goes just around the map
    mov dl, BOARD_COL - 1
    mov ch, MAP_H           ; inside: 20 rows x 40 columns
    mov cl, MAP_W * 2
    mov bl, A_FRAME
    call DrawFrame
    mov dh, 1
    mov dl, PANEL_LEFT
    mov ch, 20
    mov cl, PANEL_W
    call DrawFrame
    cmp numPlayers, 2
    jne dgs_single
    call DrawPanel2P        ; duel: a different side panel
    mov si, offset txtFooter2
    jmp dgs_footer

    ; ---- single player: separators and labels ----
dgs_single:
    mov dh, 6
    call PanelSeparator
    mov dh, 11
    call PanelSeparator
    mov dh, 14
    call PanelSeparator
    mov dh, 16
    call PanelSeparator
    mov bl, A_LABEL
    mov cl, 0
    mov dl, LABEL_COL
    mov dh, ROW_DRIVER
    mov si, offset lblDriver
    call PrintStr
    mov dh, ROW_TAXI
    mov si, offset lblTaxi
    call PrintStr
    mov dh, ROW_MODE
    mov si, offset lblMode
    call PrintStr
    mov dh, ROW_LEVEL
    mov si, offset lblLevel
    call PrintStr
    mov dh, ROW_SCORE
    mov si, offset lblScore
    call PrintStr
    mov dh, ROW_TIME
    mov si, offset lblTime
    call PrintStr
    mov dh, ROW_TRIPS
    mov si, offset lblTrips
    call PrintStr
    mov dh, ROW_FUEL
    mov si, offset lblFuel
    call PrintStr
    mov dh, ROW_COMPASS
    mov si, offset lblTarget
    call PrintStr

    ; ---- values that stay the same for the whole shift ----
    mov bl, A_VALUE
    mov dl, VAL_COL
    mov dh, ROW_DRIVER
    mov si, offset playerName
    call PrintStr
    mov dh, ROW_TAXI
    mov bl, A_HEAD          ; cab name in yellow ...
    cmp taxiType, CAB_YELLOW
    je dgs_cabName
    mov bl, A_WARN          ; ... or in red
dgs_cabName:
    call GetTaxiName
    call PrintStr
    mov dh, ROW_MODE
    mov bl, A_VALUE
    call GetModeName
    call PrintStr
    call DrawLegend
    mov si, offset txtFooter

    ; ---- key help at the bottom (SI = the footer text) ----
dgs_footer:
    mov dh, 23
    mov dl, 0
    mov cl, 80
    mov al, ' '
    mov ah, A_FOOTER
    call FillChars
    mov al, 0
    mov ah, 80
    mov bl, A_FOOTER
    call PrintCentered
    pop si
    pop dx
    pop cx
    pop bx
    pop ax
    ret
DrawGameScreen endp

; ------------------------------------------------------------------------------
; DrawPanel2P
;   Purpose : the fixed parts of the side panel in a duel
;   Input   : none
;   Output  : none (all registers kept). Player 2 is active afterwards.
;   Calls   : PanelSeparator, PrintStr, SelectPlayer, PlayerLabels, PutChar
; ------------------------------------------------------------------------------
DrawPanel2P proc
    push ax
    push bx
    push cx
    push dx
    push si
    mov dh, 5
    call PanelSeparator
    mov dh, 11
    call PanelSeparator
    mov dh, 17
    call PanelSeparator
    mov dh, 19
    call PanelSeparator

    ; ---- shared values: mode, time, level ----
    mov bl, A_LABEL
    mov cl, 0
    mov dl, LABEL_COL
    mov dh, R2_MODE
    mov si, offset lblMode
    call PrintStr
    mov dh, R2_TIME
    mov si, offset lblTime
    call PrintStr
    mov dh, R2_LEVEL
    mov si, offset lblLevel
    call PrintStr
    mov bl, A_VALUE
    mov dl, VAL_COL
    mov dh, R2_MODE
    mov si, offset txtDuel
    call PrintStr

    ; ---- one block per player ----
    mov al, 0
    call SelectPlayer
    mov dh, R2_P1
    call PlayerLabels
    mov al, 1
    call SelectPlayer
    mov dh, R2_P2
    call PlayerLabels

    ; ---- who uses which keys: "P1" / "P2" in the cab's colour ----
    mov dh, R2_KEYS
    mov dl, LABEL_COL
    mov al, 'P'
    mov ah, A_TAXI_YELLOW
    call PutChar
    inc dl
    mov al, '1'
    call PutChar
    mov dl, LABEL_COL + 3
    mov bl, A_LABEL
    mov cl, 0
    mov si, offset txtKeysP1
    call PrintStr
    inc dh
    mov dl, LABEL_COL
    mov al, 'P'
    mov ah, A_TAXI_RED
    call PutChar
    inc dl
    mov al, '2'
    call PutChar
    mov dl, LABEL_COL + 3
    mov si, offset txtKeysP2
    call PrintStr
    pop si
    pop dx
    pop cx
    pop bx
    pop ax
    ret
DrawPanel2P endp

; ------------------------------------------------------------------------------
; PlayerLabels
;   Purpose : duel panel, for the ACTIVE player: header (cab picture +
;             "PLAYER n" + name) and the labels of its 4 values below it
;   Input   : DH = row of the header
;   Output  : none (all registers kept)
;   Calls   : PutChar, PrintStr
; ------------------------------------------------------------------------------
PlayerLabels proc
    push ax
    push bx
    push cx
    push dx
    push si
    mov dl, LABEL_COL
    mov al, taxiCh1[1]      ; the player's cab, facing right
    mov ah, taxiAttr
    call PutChar
    inc dl
    mov al, taxiCh2[1]
    call PutChar
    add dl, 2
    mov si, offset txtPlayer1
    mov bl, A_HEAD
    cmp curPlayer, 0
    je plb_head
    mov si, offset txtPlayer2
    mov bl, A_WARN
plb_head:
    mov cl, 0
    call PrintStr
    add dl, 10
    mov si, offset playerName
    mov bl, A_VALUE
    call PrintStr

    ; ---- the 4 labels on the rows below ----
    mov dl, LABEL_COL
    mov bl, A_LABEL
    inc dh
    mov si, offset lblScore
    call PrintStr
    inc dh
    mov si, offset lblTrips
    call PrintStr
    inc dh
    mov si, offset lblFuel
    call PrintStr
    inc dh
    mov si, offset lblTarget
    call PrintStr
    pop si
    pop dx
    pop cx
    pop bx
    pop ax
    ret
PlayerLabels endp

; ------------------------------------------------------------------------------
; PanelSeparator
;   Purpose : a horizontal line across the side panel, joined to its frame
;   Input   : DH = row
;   Output  : none (all registers kept)
;   Calls   : PutChar, FillChars
; ------------------------------------------------------------------------------
PanelSeparator proc
    push ax
    push cx
    push dx
    mov ah, A_FRAME
    mov dl, PANEL_LEFT
    mov al, SEP_LEFT        ; joint on the left border
    call PutChar
    inc dl
    mov al, SEP_LINE        ; thin line across the panel
    mov cl, PANEL_W
    call FillChars
    add dl, PANEL_W
    mov al, SEP_RIGHT       ; joint on the right border
    call PutChar
    pop dx
    pop cx
    pop ax
    ret
PanelSeparator endp

; ------------------------------------------------------------------------------
; DrawLegend
;   Purpose : single player panel: what every symbol on the map means
;             (4 rows with 2 items each)
;   Input   : none
;   Output  : none (all registers kept)
;   Calls   : PrintStr, LegendItem
; ------------------------------------------------------------------------------
DrawLegend proc
    push ax
    push bx
    push cx
    push dx
    push si
    mov dh, ROW_LEGEND
    mov dl, LABEL_COL
    mov si, offset lblLegend
    mov bl, A_DIM
    mov cl, 0
    call PrintStr

    ; ---- row 1: passenger, target ----
    inc dh
    mov dl, LABEL_COL
    mov al, SYM_PERSON
    mov cl, ' '
    mov ah, A_PERSON
    mov si, offset lgPassenger
    call LegendItem
    mov dl, LEGEND_COL2
    mov al, SYM_TARGET1
    mov cl, SYM_TARGET2
    mov ah, A_DEST
    mov si, offset lgTarget
    call LegendItem

    ; ---- row 2: traffic, tree ----
    inc dh
    mov dl, LABEL_COL
    mov al, SYM_CAR
    mov cl, SYM_CAR
    mov ah, A_CAR_LEGEND
    mov si, offset lgTraffic
    call LegendItem
    mov dl, LEGEND_COL2
    mov al, SYM_TREE
    mov cl, ' '
    mov ah, A_TREE
    mov si, offset lgTree
    call LegendItem

    ; ---- row 3: bonus, fuel ----
    inc dh
    mov dl, LABEL_COL
    mov al, '$'
    mov cl, ' '
    mov ah, A_BONUS
    mov si, offset lgBonus
    call LegendItem
    mov dl, LEGEND_COL2
    mov al, 'F'
    mov cl, ' '
    mov ah, A_FUEL
    mov si, offset lgFuel
    call LegendItem

    ; ---- row 4: building, your cab ----
    inc dh
    mov dl, LABEL_COL
    mov al, SYM_SHADE
    mov cl, SYM_SHADE
    mov ah, A_BUILDING
    mov si, offset lgBuilding
    call LegendItem
    mov dl, LEGEND_COL2
    mov al, taxiCh1[1]      ; the cab facing right
    mov cl, taxiCh2[1]
    mov ah, taxiAttr
    mov si, offset lgYou
    call LegendItem
    pop si
    pop dx
    pop cx
    pop bx
    pop ax
    ret
DrawLegend endp

; ------------------------------------------------------------------------------
; LegendItem
;   Purpose : one legend entry: a 2-character symbol and its name
;   Input   : AL, CL = the two characters, AH = their colour,
;             SI = name, DH,DL = position
;   Output  : none (all registers kept)
;   Calls   : PutChar, PrintStr
; ------------------------------------------------------------------------------
LegendItem proc
    push ax
    push bx
    push cx
    push dx
    call PutChar            ; first character
    inc dl
    mov al, cl
    call PutChar            ; second character
    add dl, 2               ; one blank, then the name
    mov bl, A_LABEL
    mov cl, 0
    call PrintStr
    pop dx
    pop cx
    pop bx
    pop ax
    ret
LegendItem endp

; ------------------------------------------------------------------------------
; DrawBoard
;   Purpose : draw the whole city: all 400 map tiles, then everything that
;             moves on top of them
;   Input   : none
;   Output  : none (all registers kept)
;   Calls   : CalcVidOfs, DrawEntities
;   How     : two nested loops, y = 0..19 (rows) and x = 0..19 (columns).
;             SI walks through cityMap at the same time (index 0..399).
;             Every tile = 2 STOSW (2 characters with their colour).
; ------------------------------------------------------------------------------
DrawBoard proc
    push ax
    push bx
    push cx
    push dx
    push si
    push di
    push es
    mov ax, VIDEO_SEG       ; ES = video memory for STOSW
    mov es, ax
    xor si, si              ; SI = map index 0..399
    mov bh, 0               ; BH = y
brd_row:
    mov dh, bh              ; DI = start of this map row on the screen
    add dh, BOARD_ROW
    mov dl, BOARD_COL
    call CalcVidOfs
    mov bl, 0               ; BL = x
brd_col:
    mov al, cityMap[si]     ; AL = tile code of this cell
    push si                 ; SI is needed as table index for a moment
    mov ah, 0
    mov si, ax              ; SI = tile code
    mov al, tileCh1[si]     ; look the tile up in the 3 tables
    mov cl, tileCh2[si]
    mov ah, tileAttr[si]
    pop si                  ; SI = map index again
    stosw                   ; first character + colour
    mov al, cl
    stosw                   ; second character + colour
    inc si
    inc bl
    cmp bl, MAP_W
    jb brd_col              ; next column
    inc bh
    cmp bh, MAP_H
    jb brd_row              ; next row
    call DrawEntities       ; everything that moves, on top
    pop es
    pop di
    pop si
    pop dx
    pop cx
    pop bx
    pop ax
    ret
DrawBoard endp

; ------------------------------------------------------------------------------
; DrawEntities
;   Purpose : draw everything that is not a map tile
;   Input   : none
;   Output  : none (all registers kept)
;   Calls   : TargetAttr, DrawCellAt, OtherSlot, DrawTaxiCell, DrawOtherTaxi
;   Order   : targets, passengers, traffic cars, cabs (cabs last = on top)
; ------------------------------------------------------------------------------
DrawEntities proc
    push ax
    push bx
    push cx
    push si

    ; ---- the active player's target (only while carrying someone) ----
    cmp carrying, 0
    je de_target2
    mov bl, dstX
    mov bh, dstY
    mov al, SYM_TARGET1
    mov cl, SYM_TARGET2
    mov ah, destAttr
    call TargetAttr         ; blinking colour
    call DrawCellAt

    ; ---- duel: the other player's target ----
de_target2:
    cmp numPlayers, 2
    jne de_people
    call OtherSlot
    cmp byte ptr [si+PO_CARRY], 0
    je de_people
    mov bl, [si+PO_DSTX]
    mov bh, [si+PO_DSTY]
    mov al, SYM_TARGET1
    mov cl, SYM_TARGET2
    mov ah, [si+PO_DATTR]
    call TargetAttr
    call DrawCellAt

    ; ---- waiting passengers ----
de_people:
    xor si, si
de_paLoop:
    cmp si, PASS_MAX
    jae de_cars
    cmp paOn[si], 0
    je de_paNext
    mov bl, paX[si]
    mov bh, paY[si]
    mov al, SYM_PERSON
    mov cl, ' '
    mov ah, A_PERSON
    call DrawCellAt
de_paNext:
    inc si
    jmp de_paLoop

    ; ---- traffic cars ----
de_cars:
    xor si, si
de_carLoop:
    mov al, npcCount
    mov ah, 0
    cmp si, ax
    jae de_taxi
    mov bl, npcX[si]
    mov bh, npcY[si]
    mov al, SYM_CAR
    mov cl, SYM_CAR
    mov ah, npcColor[si]    ; every car has its own colour
    call DrawCellAt
    inc si
    jmp de_carLoop

    ; ---- the cab(s), last = on top ----
de_taxi:
    call DrawTaxiCell
    cmp numPlayers, 2
    jne de_done
    call DrawOtherTaxi
de_done:
    pop si
    pop cx
    pop bx
    pop ax
    ret
DrawEntities endp

; ------------------------------------------------------------------------------
; RedrawCell
;   Purpose : repaint only ONE cell, used for every move, so the whole city
;             does not have to be redrawn each time
;   Input   : BL = x, BH = y
;   Output  : none (all registers kept)
;   Calls   : CellIndex, DrawCellAt, TargetAttr, OtherSlot, DrawTaxiCell,
;             DrawOtherTaxi
;   Order   : 1. the map tile   2. a target   3. a waiting passenger
;             4. a traffic car  5. a cab      (each one paints over the last)
; ------------------------------------------------------------------------------
RedrawCell proc
    push ax
    push bx
    push cx
    push si

    ; ---- 1. the map tile ----
    call CellIndex          ; SI = index of the cell
    mov al, cityMap[si]     ; AL = tile code
    mov ah, 0
    mov si, ax              ; SI = tile code = table index
    mov al, tileCh1[si]
    mov cl, tileCh2[si]
    mov ah, tileAttr[si]
    call DrawCellAt

    ; ---- 2. the target(s) ----
    cmp carrying, 0
    je rc_target2
    cmp bl, dstX
    jne rc_target2
    cmp bh, dstY
    jne rc_target2
    mov al, SYM_TARGET1
    mov cl, SYM_TARGET2
    mov ah, destAttr
    call TargetAttr
    call DrawCellAt
rc_target2:
    cmp numPlayers, 2
    jne rc_people
    call OtherSlot
    cmp byte ptr [si+PO_CARRY], 0
    je rc_people
    cmp bl, [si+PO_DSTX]
    jne rc_people
    cmp bh, [si+PO_DSTY]
    jne rc_people
    mov al, SYM_TARGET1
    mov cl, SYM_TARGET2
    mov ah, [si+PO_DATTR]
    call TargetAttr
    call DrawCellAt

    ; ---- 3. a waiting passenger ----
rc_people:
    xor si, si
rc_paLoop:
    cmp si, PASS_MAX
    jae rc_cars
    cmp paOn[si], 0
    je rc_paNext
    cmp bl, paX[si]
    jne rc_paNext
    cmp bh, paY[si]
    jne rc_paNext
    mov al, SYM_PERSON
    mov cl, ' '
    mov ah, A_PERSON
    call DrawCellAt
rc_paNext:
    inc si
    jmp rc_paLoop

    ; ---- 4. a traffic car ----
rc_cars:
    xor si, si
rc_carLoop:
    mov al, npcCount
    mov ah, 0
    cmp si, ax
    jae rc_taxi
    cmp bl, npcX[si]
    jne rc_carNext
    cmp bh, npcY[si]
    jne rc_carNext
    mov al, SYM_CAR
    mov cl, SYM_CAR
    mov ah, npcColor[si]
    call DrawCellAt
rc_carNext:
    inc si
    jmp rc_carLoop

    ; ---- 5. the cab(s) ----
rc_taxi:
    cmp bl, taxiX
    jne rc_taxi2
    cmp bh, taxiY
    jne rc_taxi2
    call DrawTaxiCell
rc_taxi2:
    cmp numPlayers, 2
    jne rc_done
    call OtherSlot
    cmp bl, [si+PO_X]
    jne rc_done
    cmp bh, [si+PO_Y]
    jne rc_done
    call DrawOtherTaxi
rc_done:
    pop si
    pop cx
    pop bx
    pop ax
    ret
RedrawCell endp

; ------------------------------------------------------------------------------
; RedrawTargets
;   Purpose : repaint the target cell of every player who carries someone
;             (called twice a second, so the targets blink)
;   Input   : none
;   Output  : none (all registers kept)
;   Calls   : RedrawCell, OtherSlot
; ------------------------------------------------------------------------------
RedrawTargets proc
    push bx
    push si
    cmp carrying, 0
    je rdt_other
    mov bl, dstX
    mov bh, dstY
    call RedrawCell
rdt_other:
    cmp numPlayers, 2
    jne rdt_done
    call OtherSlot
    cmp byte ptr [si+PO_CARRY], 0
    je rdt_done
    mov bl, [si+PO_DSTX]
    mov bh, [si+PO_DSTY]
    call RedrawCell
rdt_done:
    pop si
    pop bx
    ret
RedrawTargets endp

; ------------------------------------------------------------------------------
; TargetAttr
;   Purpose : the colour a target has right now (targets blink)
;   Input   : AH = the target's own colour
;   Output  : AH = the colour to draw it with
;   Rules   : blinkOn = 0 -> its own colour
;             blinkOn = 1 -> single player: green -> light green,
;                            duel: player colour -> green
; ------------------------------------------------------------------------------
TargetAttr proc
    cmp blinkOn, 0
    je tga_done             ; first half second: own colour
    cmp ah, A_DEST
    jne tga_green
    mov ah, A_DEST_ALT
    jmp tga_done
tga_green:
    mov ah, A_DEST
tga_done:
    ret
TargetAttr endp

; ------------------------------------------------------------------------------
; DrawTaxiCell
;   Purpose : draw the active cab facing its current direction
;   Input   : none
;   Output  : none (all registers kept)
;   Calls   : DrawCellAt
; ------------------------------------------------------------------------------
DrawTaxiCell proc
    push ax
    push bx
    push cx
    push si
    mov al, taxiDir         ; SI = direction = index into the picture tables
    mov ah, 0
    mov si, ax
    mov al, taxiCh1[si]
    mov cl, taxiCh2[si]
    mov ah, taxiAttr
    mov bl, taxiX
    mov bh, taxiY
    call DrawCellAt
    pop si
    pop cx
    pop bx
    pop ax
    ret
DrawTaxiCell endp

; ------------------------------------------------------------------------------
; DrawOtherTaxi
;   Purpose : duel: draw the cab of the player that is NOT active, straight
;             from its save slot
;   Input   : none
;   Output  : none (all registers kept)
;   Calls   : OtherSlot, DrawCellAt
; ------------------------------------------------------------------------------
DrawOtherTaxi proc
    push ax
    push bx
    push cx
    push si
    push di
    call OtherSlot          ; SI = the other player's block
    mov al, [si+PO_DIR]     ; DI = its direction = picture index
    mov ah, 0
    mov di, ax
    mov bl, [si+PO_X]
    mov bh, [si+PO_Y]
    mov ah, [si+PO_ATTR]
    mov al, taxiCh1[di]
    mov cl, taxiCh2[di]
    call DrawCellAt
    pop di
    pop si
    pop cx
    pop bx
    pop ax
    ret
DrawOtherTaxi endp

; ------------------------------------------------------------------------------
; DrawCellAt
;   Purpose : draw 2 characters into one map cell
;   Input   : BL = x, BH = y, AL = left character, CL = right character,
;             AH = colour
;   Output  : none (all registers kept)
;   Calls   : CalcVidOfs
;   How     : screen row = BOARD_ROW + y, screen column = BOARD_COL + 2 * x
; ------------------------------------------------------------------------------
DrawCellAt proc
    push ax
    push dx
    push di
    push es
    mov dh, bh              ; screen row = BOARD_ROW + y
    add dh, BOARD_ROW
    mov dl, bl              ; screen col = BOARD_COL + 2 * x
    shl dl, 1
    add dl, BOARD_COL
    call CalcVidOfs         ; DI = offset in video memory
    push ax                 ; keep characters + colour while AX loads ES
    mov ax, VIDEO_SEG
    mov es, ax
    pop ax
    stosw                   ; left character + colour
    mov al, cl
    stosw                   ; right character + colour
    pop es
    pop di
    pop dx
    pop ax
    ret
DrawCellAt endp
