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
;    * Road and building cells use their own picture number from cellLook
;      instead of the tile code. BuildLooks chooses those numbers once at
;      the start by looking at the neighbours of every cell (lane lines,
;      roofs, front walls). Without a VGA card cellLook = the tile codes.
;    * Cars and cabs: the direction is the index into the character tables
;      (carCh1, taxiCh1 ...), so each one is drawn facing the way it drives.
;    * DrawBoard writes the tiles with STOSW (ES = video memory) because it
;      goes through all 400 cells; single cells use DrawCellAt.
;
;  PROCEDURES
;    BuildLooks      chooses the picture of every road and building cell
;    RoadLook        AL = plain road or a road with a lane line, for cell BL,BH
;    WallLook        AL = the roof or front wall picture for building cell BL,BH
;    LaneSide        CF = 1 if cell BL,BH is one lane of a two-lane road
;    TemplateAt      AL = city plan code next to cell BL,BH (C_WALL outside)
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
;
;  REGISTER USE FOR TEXT OUTPUT (the same in all screen code)
;    DH = row, DL = column, BL = colour, SI = text, CL = field width
; ==============================================================================

; ------------------------------------------------------------------------------
; BuildLooks
;   Purpose : choose the picture of every road and building cell, once at
;             the start of the program (roads and buildings never change)
;   Input   : none (reads vgaOn and cityTemplate)
;   Output  : none (all registers kept). cellLook is filled.
;   Calls   : RoadLook, WallLook
;   Steps   : 1. copy cityTemplate into cellLook: every cell keeps its own
;                code. That is all plain text mode needs.
;             2. VGA only: go through all cells, row after row, and ask
;                RoadLook / WallLook for the picture of each road and
;                building cell. The fuel station keeps its code.
; ------------------------------------------------------------------------------
BuildLooks proc
    push ax                 ; save the registers we use
    push bx
    push cx
    push si
    push di

    ; ---- 1. start with the codes of the city plan ----
    mov si, offset cityTemplate ; copy 400 bytes: cityTemplate -> cellLook
    mov di, offset cellLook
    mov cx, MAP_SIZE
    rep movsb               ; copy CX bytes from DS:SI to ES:DI
    cmp vgaOn, 0
    je bl_done              ; no VGA card: the codes are the pictures

    ; ---- 2. VGA: a picture for every road and building cell ----
    xor si, si              ; SI = map index 0..399
    mov cl, 0               ; CL = colour set of the current block (WallLook)
    mov bh, 0               ; BH = y
bl_row:
    mov bl, 0               ; BL = x
bl_cell:
    mov al, cityTemplate[si]    ; AL = what the city plan has here
    cmp al, C_WALL
    je bl_wall
    cmp al, C_FREE
    jne bl_next             ; the fuel station keeps its code
    call RoadLook           ; road: AL = plain or with a lane line
    jmp bl_store
bl_wall:
    call WallLook           ; building: AL = a roof or a front wall
bl_store:
    mov cellLook[si], al
bl_next:
    inc si                  ; the next cell
    inc bl                  ; x + 1
    cmp bl, MAP_W
    jb bl_cell
    inc bh                  ; y + 1
    cmp bh, MAP_H
    jb bl_row
bl_done:
    pop di                  ; restore in reverse order
    pop si
    pop cx
    pop bx
    pop ax
    ret
BuildLooks endp

; ------------------------------------------------------------------------------
; RoadLook
;   Purpose : the picture of a road cell: plain road, or one lane of a
;             two-lane road with a lane line on the side of the other lane
;   Input   : BL = x, BH = y (a road cell)
;   Output  : AL = picture number (C_FREE or LOOK_LANE_B/T/R/L)
;   Calls   : LaneSide
;   Note    : DX holds one step as DL = dx, DH = dy; 0FFh = -1, so
;             0FF00h = one row up and 00FFh = one column to the left.
; ------------------------------------------------------------------------------
RoadLook proc
    push dx                 ; save the register we use (AL is the result)
    mov al, LOOK_LANE_B     ; the other lane below: line along the bottom
    mov dx, 0100h           ;   DH = +1, DL = 0
    call LaneSide
    jc rl_done
    mov al, LOOK_LANE_T     ; the other lane above: line along the top
    mov dx, 0FF00h          ;   DH = -1, DL = 0
    call LaneSide
    jc rl_done
    mov al, LOOK_LANE_R     ; the other lane on the right
    mov dx, 0001h           ;   DH = 0, DL = +1
    call LaneSide
    jc rl_done
    mov al, LOOK_LANE_L     ; the other lane on the left
    mov dx, 00FFh           ;   DH = 0, DL = -1
    call LaneSide
    jc rl_done
    mov al, C_FREE          ; none of them: a plain road
rl_done:
    pop dx
    ret
RoadLook endp

; ------------------------------------------------------------------------------
; LaneSide
;   Purpose : is cell BL,BH one lane of a two-lane road whose other lane is
;             one step in direction DL,DH?
;   Input   : BL = x, BH = y, DL = dx, DH = dy (one step: -1, 0 or +1)
;   Output  : CF = 1 yes, CF = 0 no (all registers kept)
;   Calls   : TemplateAt
;   Rules   : yes when there is road 1 step that way, but no road 1 step
;             the other way and no road 2 steps that way (exactly 2 lanes)
;   How     : NEG turns +1 into -1 and back; SHL by 1 doubles a step
;             (-1 = 0FFh becomes 0FEh = -2)
; ------------------------------------------------------------------------------
LaneSide proc
    push ax                 ; save the registers we use
    push dx
    call TemplateAt         ; 1 step that way ...
    cmp al, C_WALL
    je lane_no              ; ... is not a road: no
    neg dl                  ; 1 step the other way ...
    neg dh
    call TemplateAt
    cmp al, C_WALL
    jne lane_no             ; ... is a road too: a wider road, no
    neg dl                  ; 2 steps the first way ...
    neg dh
    shl dl, 1
    shl dh, 1
    call TemplateAt
    cmp al, C_WALL
    jne lane_no             ; ... is a road: a third lane, no
    stc                     ; CF = 1: exactly two lanes
    jmp lane_done
lane_no:
    clc                     ; CF = 0
lane_done:
    pop dx                  ; restore in reverse order (POP keeps the flags)
    pop ax
    ret
LaneSide endp

; ------------------------------------------------------------------------------
; WallLook
;   Purpose : the picture of a building cell. A block is drawn as a roof row
;             (its top row) with a front wall with windows in the row below.
;   Input   : BL = x, BH = y, SI = map index of the cell,
;             CL = colour set of the current block (0 or COLOUR_SET)
;   Output  : AL = picture number, AH = part (0..3),
;             CL = colour set (switched at a new block)
;   Calls   : TemplateAt
;   Steps   : 1. part: 0 = left edge (no building on the left), 3 = right
;                edge (none on the right), else a middle part: 1 or 2,
;                taking turns with x (2 = air conditioner / door)
;             2. a building above: a front wall = the roof picture above + 8
;             3. otherwise a roof: a left edge starts a new block, so the
;                colour set switches (brick <-> sand); picture =
;                LOOK_ROOF + colour set + part
; ------------------------------------------------------------------------------
WallLook proc
    push dx                 ; save the registers we use (AX, CL are results)
    push di

    ; ---- 1. which part of the block ----
    mov dx, 00FFh           ; the cell on the left
    call TemplateAt
    mov ah, 0               ; part 0 = left edge
    cmp al, C_WALL
    jne wl_part
    mov dx, 0001h           ; the cell on the right
    call TemplateAt
    mov ah, 3               ; part 3 = right edge
    cmp al, C_WALL
    jne wl_part
    mov ah, bl              ; a middle part: x AND 1 = 0 or 1 ...
    and ah, 1
    inc ah                  ; ... + 1 = part 1 or 2
wl_part:

    ; ---- 2. a building above: this is the front wall ----
    cmp bh, 0
    je wl_roof              ; the top row has nothing above it
    mov di, si              ; DI = index of the cell above (y - 1)
    sub di, MAP_W
    cmp cityTemplate[di], C_WALL
    jne wl_roof             ; nothing built above: the roof row
    mov al, cellLook[di]    ; the picture above ...
    cmp al, LOOK_WALL
    jae wl_done             ; ... a wall already (a tall block): the same again
    add al, LOOK_WALL_OFS   ; ... a roof: its wall, same part and colours
    jmp wl_done

    ; ---- 3. the roof row ----
wl_roof:
    cmp ah, 0
    jne wl_roofPic          ; a left edge starts a new block:
    xor cl, COLOUR_SET      ;   switch the colour set (0 <-> 4)
wl_roofPic:
    mov al, LOOK_ROOF       ; picture = LOOK_ROOF + colour set + part
    add al, cl
    add al, ah
wl_done:
    pop di                  ; restore in reverse order
    pop dx
    ret
WallLook endp

; ------------------------------------------------------------------------------
; TemplateAt
;   Purpose : what the city plan (cityTemplate) has next to cell BL,BH
;   Input   : BL = x, BH = y, DL = dx, DH = dy (signed: 0FFh = -1)
;   Output  : AL = the code at x + dx, y + dy; C_WALL outside the city
;             (all other registers kept)
;   Calls   : CellIndex
;   Note    : x - 1 at the left edge gives 255 (0FFh), so one UNSIGNED
;             compare "x >= 20" catches both edges at once
; ------------------------------------------------------------------------------
TemplateAt proc
    push bx                 ; save the registers we use
    push si
    add bl, dl              ; BL,BH = the neighbour cell
    add bh, dh
    mov al, C_WALL          ; outside the city counts as a building
    cmp bl, MAP_W
    jae tpl_done            ; x outside 0..19
    cmp bh, MAP_H
    jae tpl_done            ; y outside 0..19
    call CellIndex          ; SI = y * 20 + x
    mov al, cityTemplate[si]
tpl_done:
    pop si                  ; restore in reverse order
    pop bx
    ret
TemplateAt endp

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
    push ax                 ; save the registers we use
    push bx
    push cx
    push dx
    push si
    mov bl, A_SCREEN        ; background colour of the whole screen
    call ClearScreen
    mov si, offset txtTitleBar  ; the blue bar on row 0
    call DrawTitleBar

    ; ---- frame around the city and around the side panel ----
    mov dh, BOARD_ROW - 1   ; the city frame goes just around the map
    mov dl, BOARD_COL - 1
    mov ch, MAP_H           ; inside: 20 rows x 40 columns
    mov cl, MAP_W * 2
    mov bl, A_FRAME         ; frame colour
    call DrawFrame
    mov dh, 1               ; the side panel frame: row 1 ...
    mov dl, PANEL_LEFT      ; ... at the panel's left column
    mov ch, 20              ; inside: 20 rows
    mov cl, PANEL_W         ; inside: the panel width
    call DrawFrame
    cmp numPlayers, 2
    jne dgs_single          ; single player panel
    call DrawPanel2P        ; duel: a different side panel
    mov si, offset txtFooter2   ; and a footer with both players' keys
    jmp dgs_footer

    ; ---- single player: separators and labels ----
dgs_single:
    mov dh, 6               ; thin lines that split the panel into parts
    call PanelSeparator
    mov dh, 11
    call PanelSeparator
    mov dh, 14
    call PanelSeparator
    mov dh, 16
    call PanelSeparator
    mov bl, A_LABEL         ; labels in the label colour
    mov cl, 0               ; no padding
    mov dl, LABEL_COL       ; all labels start in this column
    mov dh, ROW_DRIVER
    mov si, offset lblDriver    ; "Driver"
    call PrintStr
    mov dh, ROW_TAXI
    mov si, offset lblTaxi      ; "Cab"
    call PrintStr
    mov dh, ROW_MODE
    mov si, offset lblMode      ; "Mode"
    call PrintStr
    mov dh, ROW_LEVEL
    mov si, offset lblLevel     ; "Level"
    call PrintStr
    mov dh, ROW_SCORE
    mov si, offset lblScore     ; "Score"
    call PrintStr
    mov dh, ROW_TIME
    mov si, offset lblTime      ; "Time"
    call PrintStr
    mov dh, ROW_TRIPS
    mov si, offset lblTrips     ; "Trips"
    call PrintStr
    mov dh, ROW_FUEL
    mov si, offset lblFuel      ; "Fuel"
    call PrintStr
    mov dh, ROW_COMPASS
    mov si, offset lblTarget    ; "Target"
    call PrintStr

    ; ---- values that stay the same for the whole shift ----
    mov bl, A_VALUE         ; values in the value colour
    mov dl, VAL_COL         ; all values start in this column
    mov dh, ROW_DRIVER
    mov si, offset playerName   ; the driver's name
    call PrintStr
    mov dh, ROW_TAXI
    mov bl, A_HEAD          ; cab name in yellow ...
    cmp taxiType, CAB_YELLOW
    je dgs_cabName
    mov bl, A_WARN          ; ... or in red
dgs_cabName:
    call GetTaxiName        ; SI = name of the cab
    call PrintStr
    mov dh, ROW_MODE
    mov bl, A_VALUE
    call GetModeName        ; SI = name of the game mode
    call PrintStr
    call DrawLegend         ; the symbol list at the bottom of the panel
    mov si, offset txtFooter    ; the single player key help

    ; ---- key help at the bottom (SI = the footer text) ----
dgs_footer:
    mov dh, 23              ; row 23, from column 0 ...
    mov dl, 0
    mov cl, 80              ; ... 80 blanks in the footer colour
    mov al, ' '
    mov ah, A_FOOTER
    call FillChars
    mov al, 0               ; the text centred across all 80 columns
    mov ah, 80
    mov bl, A_FOOTER
    call PrintCentered
    pop si                  ; restore in reverse order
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
    push ax                 ; save the registers we use
    push bx
    push cx
    push dx
    push si
    mov dh, 5               ; thin lines that split the panel into parts
    call PanelSeparator
    mov dh, 11
    call PanelSeparator
    mov dh, 17
    call PanelSeparator
    mov dh, 19
    call PanelSeparator

    ; ---- shared values: mode, time, level ----
    mov bl, A_LABEL         ; labels in the label colour
    mov cl, 0               ; no padding
    mov dl, LABEL_COL
    mov dh, R2_MODE
    mov si, offset lblMode      ; "Mode"
    call PrintStr
    mov dh, R2_TIME
    mov si, offset lblTime      ; "Time"
    call PrintStr
    mov dh, R2_LEVEL
    mov si, offset lblLevel     ; "Level"
    call PrintStr
    mov bl, A_VALUE         ; the mode value: "DUEL"
    mov dl, VAL_COL
    mov dh, R2_MODE
    mov si, offset txtDuel
    call PrintStr

    ; ---- one block per player ----
    mov al, 0               ; player 1 active ...
    call SelectPlayer
    mov dh, R2_P1           ; ... its block starts on this row
    call PlayerLabels
    mov al, 1               ; player 2 active ...
    call SelectPlayer
    mov dh, R2_P2           ; ... its block starts on this row
    call PlayerLabels

    ; ---- who uses which keys: "P1" / "P2" in the cab's colour ----
    mov dh, R2_KEYS
    mov dl, LABEL_COL
    mov al, 'P'             ; "P" ...
    mov ah, A_TAXI_YELLOW   ; ... in the yellow cab's colour
    call PutChar
    inc dl
    mov al, '1'             ; "1"
    call PutChar
    mov dl, LABEL_COL + 3   ; then player 1's keys
    mov bl, A_LABEL
    mov cl, 0
    mov si, offset txtKeysP1
    call PrintStr
    inc dh                  ; the next row: player 2
    mov dl, LABEL_COL
    mov al, 'P'             ; "P" ...
    mov ah, A_TAXI_RED      ; ... in the red cab's colour
    call PutChar
    inc dl
    mov al, '2'             ; "2"
    call PutChar
    mov dl, LABEL_COL + 3   ; then player 2's keys
    mov si, offset txtKeysP2
    call PrintStr
    pop si                  ; restore in reverse order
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
    push ax                 ; save the registers we use
    push bx
    push cx
    push dx
    push si
    mov dl, LABEL_COL
    mov al, taxiCh1[1]      ; the player's cab, facing right
    mov ah, taxiAttr        ; in the cab's colour
    call PutChar            ; left half of the picture
    inc dl
    mov al, taxiCh2[1]
    call PutChar            ; right half of the picture
    add dl, 2               ; one blank, then the header text
    mov si, offset txtPlayer1   ; "PLAYER 1" in yellow ...
    mov bl, A_HEAD
    cmp curPlayer, 0
    je plb_head
    mov si, offset txtPlayer2   ; ... or "PLAYER 2" in red
    mov bl, A_WARN
plb_head:
    mov cl, 0               ; no padding
    call PrintStr
    add dl, 10              ; after the header text ...
    mov si, offset playerName   ; ... the player's name
    mov bl, A_VALUE
    call PrintStr

    ; ---- the 4 labels on the rows below ----
    mov dl, LABEL_COL       ; back to the label column
    mov bl, A_LABEL
    inc dh
    mov si, offset lblScore     ; "Score"
    call PrintStr
    inc dh
    mov si, offset lblTrips     ; "Trips"
    call PrintStr
    inc dh
    mov si, offset lblFuel      ; "Fuel"
    call PrintStr
    inc dh
    mov si, offset lblTarget    ; "Target"
    call PrintStr
    pop si                  ; restore in reverse order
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
    push ax                 ; save the registers we use
    push cx
    push dx
    mov ah, A_FRAME         ; the same colour as the frame
    mov dl, PANEL_LEFT      ; start on the panel's left border
    mov al, SEP_LEFT        ; joint on the left border
    call PutChar
    inc dl
    mov al, SEP_LINE        ; thin line across the panel
    mov cl, PANEL_W
    call FillChars
    add dl, PANEL_W         ; jump to the right border
    mov al, SEP_RIGHT       ; joint on the right border
    call PutChar
    pop dx                  ; restore in reverse order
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
    push ax                 ; save the registers we use
    push bx
    push cx
    push dx
    push si
    mov dh, ROW_LEGEND      ; the heading of the legend
    mov dl, LABEL_COL
    mov si, offset lblLegend
    mov bl, A_DIM
    mov cl, 0
    call PrintStr

    ; ---- row 1: passenger, target ----
    ; (every symbol comes from the same tables the map uses, so the
    ;  legend shows the VGA pictures too when there is a VGA card)
    inc dh
    mov dl, LABEL_COL       ; left item
    mov al, personCh1       ; a waiting passenger
    mov cl, personCh2
    mov ah, A_PERSON
    mov si, offset lgPassenger
    call LegendItem
    mov dl, LEGEND_COL2     ; right item
    mov al, targetCh1       ; the drop-off target
    mov cl, targetCh2
    mov ah, A_DEST
    mov si, offset lgTarget
    call LegendItem

    ; ---- row 2: traffic, tree ----
    inc dh
    mov dl, LABEL_COL
    mov al, carCh1[DIR_RIGHT]   ; a traffic car facing right
    mov cl, carCh2[DIR_RIGHT]
    mov ah, A_CAR_LEGEND
    mov si, offset lgTraffic
    call LegendItem
    mov dl, LEGEND_COL2
    mov al, tileCh1[C_TREE]     ; a tree
    mov cl, tileCh2[C_TREE]
    mov ah, tileAttr[C_TREE]
    mov si, offset lgTree
    call LegendItem

    ; ---- row 3: bonus, fuel ----
    inc dh
    mov dl, LABEL_COL
    mov al, tileCh1[C_BONUS]    ; bonus cash
    mov cl, tileCh2[C_BONUS]
    mov ah, tileAttr[C_BONUS]
    mov si, offset lgBonus
    call LegendItem
    mov dl, LEGEND_COL2
    mov al, tileCh1[C_FUEL]     ; fuel station
    mov cl, tileCh2[C_FUEL]
    mov ah, tileAttr[C_FUEL]
    mov si, offset lgFuel
    call LegendItem

    ; ---- row 4: building, your cab ----
    inc dh
    mov dl, LABEL_COL
    mov al, tileCh1[C_WALL]     ; a building
    mov cl, tileCh2[C_WALL]
    mov ah, tileAttr[C_WALL]
    mov si, offset lgBuilding
    call LegendItem
    mov dl, LEGEND_COL2
    mov al, taxiCh1[1]      ; the cab facing right
    mov cl, taxiCh2[1]
    mov ah, taxiAttr
    mov si, offset lgYou
    call LegendItem
    pop si                  ; restore in reverse order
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
    push ax                 ; save the registers we use
    push bx
    push cx
    push dx
    call PutChar            ; first character
    inc dl
    mov al, cl
    call PutChar            ; second character
    add dl, 2               ; one blank, then the name
    mov bl, A_LABEL
    mov cl, 0               ; no padding
    call PrintStr
    pop dx                  ; restore in reverse order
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
;             Road and building cells take their picture number from
;             cellLook, the others (tree, $, fuel) use their tile code.
;             Every tile = 2 STOSW (2 characters with their colour).
; ------------------------------------------------------------------------------
DrawBoard proc
    push ax                 ; save the registers we use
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
    cmp al, C_WALL          ; road (0) or building (1)?
    ja brd_tile             ; no: tree, $ or fuel, drawn by its code
    mov al, cellLook[si]    ; yes: the picture BuildLooks chose for this cell
brd_tile:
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
    inc si                  ; next map cell
    inc bl                  ; x + 1
    cmp bl, MAP_W
    jb brd_col              ; next column
    inc bh                  ; y + 1
    cmp bh, MAP_H
    jb brd_row              ; next row
    call DrawEntities       ; everything that moves, on top
    pop es                  ; restore in reverse order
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
    push ax                 ; save the registers we use
    push bx
    push cx
    push si
    push di

    ; ---- the active player's target (only while carrying someone) ----
    cmp carrying, 0
    je de_target2           ; nobody in the cab: no target
    mov bl, dstX            ; BL,BH = the target cell
    mov bh, dstY
    mov al, targetCh1       ; the target symbol
    mov cl, targetCh2
    mov ah, destAttr        ; the player's target colour
    call TargetAttr         ; blinking colour
    call DrawCellAt

    ; ---- duel: the other player's target ----
de_target2:
    cmp numPlayers, 2
    jne de_people           ; single player: no second target
    call OtherSlot          ; SI = the other player's block
    cmp byte ptr [si+PO_CARRY], 0
    je de_people            ; the other cab is empty
    mov bl, [si+PO_DSTX]    ; its target cell
    mov bh, [si+PO_DSTY]
    mov al, targetCh1
    mov cl, targetCh2
    mov ah, [si+PO_DATTR]   ; its target colour
    call TargetAttr
    call DrawCellAt

    ; ---- waiting passengers ----
de_people:
    xor si, si              ; SI = passenger slot 0
de_paLoop:
    cmp si, PASS_MAX
    jae de_cars             ; all slots done
    cmp paOn[si], 0
    je de_paNext            ; empty slot
    mov bl, paX[si]         ; where this passenger stands
    mov bh, paY[si]
    mov al, personCh1       ; the passenger symbol
    mov cl, personCh2
    mov ah, A_PERSON
    call DrawCellAt
de_paNext:
    inc si                  ; the next slot
    jmp de_paLoop

    ; ---- traffic cars ----
de_cars:
    xor si, si              ; SI = car number 0
de_carLoop:
    mov al, npcCount        ; AX = number of cars
    mov ah, 0
    cmp si, ax
    jae de_taxi             ; all cars drawn
    mov bl, npcX[si]        ; where this car is
    mov bh, npcY[si]
    mov al, npcDir[si]      ; DI = its direction = index into the car tables
    mov ah, 0
    mov di, ax
    mov al, carCh1[di]      ; the car facing the way it drives
    mov cl, carCh2[di]
    mov ah, npcColor[si]    ; every car has its own colour
    call DrawCellAt
    inc si                  ; the next car
    jmp de_carLoop

    ; ---- the cab(s), last = on top ----
de_taxi:
    call DrawTaxiCell       ; the active cab
    cmp numPlayers, 2
    jne de_done
    call DrawOtherTaxi      ; duel: the other cab too
de_done:
    pop di                  ; restore in reverse order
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
    push ax                 ; save the registers we use
    push bx
    push cx
    push si
    push di

    ; ---- 1. the map tile ----
    call CellIndex          ; SI = index of the cell
    mov al, cityMap[si]     ; AL = tile code
    cmp al, C_WALL          ; road (0) or building (1)?
    ja rc_tile              ; no: tree, $ or fuel, drawn by its code
    mov al, cellLook[si]    ; yes: its own picture (lane line, roof, wall)
rc_tile:
    mov ah, 0
    mov si, ax              ; SI = tile code = table index
    mov al, tileCh1[si]     ; left character of this tile
    mov cl, tileCh2[si]     ; right character
    mov ah, tileAttr[si]    ; colour
    call DrawCellAt

    ; ---- 2. the target(s) ----
    cmp carrying, 0
    je rc_target2           ; no passenger: no target
    cmp bl, dstX            ; is this cell the target?
    jne rc_target2
    cmp bh, dstY
    jne rc_target2
    mov al, targetCh1       ; yes: draw the target symbol
    mov cl, targetCh2
    mov ah, destAttr
    call TargetAttr         ; in its blinking colour
    call DrawCellAt
rc_target2:
    cmp numPlayers, 2
    jne rc_people           ; single player: only one target
    call OtherSlot          ; SI = the other player's block
    cmp byte ptr [si+PO_CARRY], 0
    je rc_people            ; the other cab is empty
    cmp bl, [si+PO_DSTX]    ; is this cell its target?
    jne rc_people
    cmp bh, [si+PO_DSTY]
    jne rc_people
    mov al, targetCh1
    mov cl, targetCh2
    mov ah, [si+PO_DATTR]
    call TargetAttr
    call DrawCellAt

    ; ---- 3. a waiting passenger ----
rc_people:
    xor si, si              ; SI = passenger slot 0
rc_paLoop:
    cmp si, PASS_MAX
    jae rc_cars             ; all slots checked
    cmp paOn[si], 0
    je rc_paNext            ; empty slot
    cmp bl, paX[si]         ; does this passenger stand here?
    jne rc_paNext
    cmp bh, paY[si]
    jne rc_paNext
    mov al, personCh1       ; yes: draw the passenger
    mov cl, personCh2
    mov ah, A_PERSON
    call DrawCellAt
rc_paNext:
    inc si                  ; the next slot
    jmp rc_paLoop

    ; ---- 4. a traffic car ----
rc_cars:
    xor si, si              ; SI = car number 0
rc_carLoop:
    mov al, npcCount        ; AX = number of cars
    mov ah, 0
    cmp si, ax
    jae rc_taxi             ; all cars checked
    cmp bl, npcX[si]        ; is this car here?
    jne rc_carNext
    cmp bh, npcY[si]
    jne rc_carNext
    mov al, npcDir[si]      ; yes: DI = its direction ...
    mov ah, 0
    mov di, ax
    mov al, carCh1[di]      ; ... so it faces the way it drives
    mov cl, carCh2[di]
    mov ah, npcColor[si]
    call DrawCellAt
rc_carNext:
    inc si                  ; the next car
    jmp rc_carLoop

    ; ---- 5. the cab(s) ----
rc_taxi:
    cmp bl, taxiX           ; is the active cab here?
    jne rc_taxi2
    cmp bh, taxiY
    jne rc_taxi2
    call DrawTaxiCell       ; yes: draw it on top
rc_taxi2:
    cmp numPlayers, 2
    jne rc_done
    call OtherSlot          ; duel: is the other cab here?
    cmp bl, [si+PO_X]
    jne rc_done
    cmp bh, [si+PO_Y]
    jne rc_done
    call DrawOtherTaxi      ; yes: draw it on top
rc_done:
    pop di                  ; restore in reverse order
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
    push bx                 ; save the registers we use
    push si
    cmp carrying, 0
    je rdt_other            ; the active cab has no target
    mov bl, dstX            ; repaint the active player's target
    mov bh, dstY
    call RedrawCell
rdt_other:
    cmp numPlayers, 2
    jne rdt_done
    call OtherSlot          ; SI = the other player's block
    cmp byte ptr [si+PO_CARRY], 0
    je rdt_done             ; the other cab has no target
    mov bl, [si+PO_DSTX]    ; repaint the other player's target
    mov bh, [si+PO_DSTY]
    call RedrawCell
rdt_done:
    pop si                  ; restore in reverse order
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
    jne tga_green           ; a player colour (duel)
    mov ah, A_DEST_ALT      ; green -> light green
    jmp tga_done
tga_green:
    mov ah, A_DEST          ; player colour -> green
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
    push ax                 ; save the registers we use
    push bx
    push cx
    push si
    mov al, taxiDir         ; SI = direction = index into the picture tables
    mov ah, 0
    mov si, ax
    mov al, taxiCh1[si]     ; left half of the cab picture
    mov cl, taxiCh2[si]     ; right half
    mov ah, taxiAttr        ; the cab's colour
    mov bl, taxiX           ; where the cab is
    mov bh, taxiY
    call DrawCellAt
    pop si                  ; restore in reverse order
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
    push ax                 ; save the registers we use
    push bx
    push cx
    push si
    push di
    call OtherSlot          ; SI = the other player's block
    mov al, [si+PO_DIR]     ; DI = its direction = picture index
    mov ah, 0
    mov di, ax
    mov bl, [si+PO_X]       ; where that cab is
    mov bh, [si+PO_Y]
    mov ah, [si+PO_ATTR]    ; its colour
    mov al, taxiCh1[di]     ; left half of the picture
    mov cl, taxiCh2[di]     ; right half
    call DrawCellAt
    pop di                  ; restore in reverse order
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
    push ax                 ; save the registers we use
    push dx
    push di
    push es
    mov dh, bh              ; screen row = BOARD_ROW + y
    add dh, BOARD_ROW
    mov dl, bl              ; screen col = BOARD_COL + 2 * x
    shl dl, 1               ; x * 2 (SHL by 1 = multiply by 2)
    add dl, BOARD_COL
    call CalcVidOfs         ; DI = offset in video memory
    push ax                 ; keep characters + colour while AX loads ES
    mov ax, VIDEO_SEG
    mov es, ax
    pop ax
    stosw                   ; left character + colour
    mov al, cl
    stosw                   ; right character + colour
    pop es                  ; restore in reverse order
    pop di
    pop dx
    pop ax
    ret
DrawCellAt endp
