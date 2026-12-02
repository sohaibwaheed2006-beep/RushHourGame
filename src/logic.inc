; ==============================================================================
;  logic.inc  -  Game logic: driving, crashes, passengers and levels
;  Part of RUSH HOUR - CITY TAXI  (main file: RUSHHOUR.asm)
; ==============================================================================
;
;  WHAT THIS FILE DOES
;    The rules of the game: what happens when the active player drives one
;    step or presses the action key (SPACE / ENTER).
;
;  KEY IDEAS
;    * Collision detection: before the cab moves, IsOccupied (world.inc)
;      says what is in the next cell. The cab only moves into free road,
;      bonus cash or a fuel station.
;    * Distance = |dx| + |dy| ("Manhattan distance", DistToTaxi): a
;      passenger can be picked up when the distance is exactly 1.
;    * DIV gives the remainder in DX: totalTrips mod 3 = 0 means level up.
;    * Only the cells that change are repainted (RedrawCell), not the
;      whole city.
;    * Every event has its own sound effect (PlayTune with a tune table
;      from data.inc): coin, fuel, warning, crash, pick-up, drop-off ...
;
;  PROCEDURES
;    MoveTaxi           tries to drive one cell in direction AL
;    Crash              crash into AL (tree, car or pedestrian): penalty or game over
;    TaxiAction         SPACE / ENTER: pick up a passenger or drop one off
;    ChooseDestination  a free cell that is far enough from the cab
;    CheckLevelUp       every 3 drop-offs: level up, one more car, faster traffic
;    SetMessage         shows the text at SI in colour AH for about 3 seconds
; ==============================================================================

; ------------------------------------------------------------------------------
; MoveTaxi
;   Purpose : drive the active cab one cell
;   Input   : AL = direction (DIR_UP, DIR_RIGHT, DIR_DOWN or DIR_LEFT)
;   Output  : none (all registers kept). May change taxiX, taxiY,
;             fuelLeft, score and the message.
;   Calls   : StepPos, IsOccupied, Crash, CellIndex, SetMessage, PlayTune,
;             PlaceBonus, RedrawCell
;   Steps   : 1. turn the cab and work out the cell in front of it
;             2. look what is in that cell:
;                  road             -> drive, burn 1 fuel
;                  $ bonus cash     -> +10, a new $ elsewhere, drive
;                  F fuel station   -> full tank, drive (costs no fuel)
;                  building / edge  -> stay
;                  tree, car, person-> Crash, stay
;             3. repaint the new cell and the old cell
;   Registers while it runs:
;             DL,DH = the OLD position (x, y)    BL,BH = the NEW position
; ------------------------------------------------------------------------------
MoveTaxi proc
    push ax                 ; save the registers we use
    push bx
    push dx
    push si

    ; ---- 1. turn, and find the cell in front of the cab ----
    mov taxiDir, al         ; the cab turns even if it cannot move
    mov dl, taxiX           ; DL,DH = where the cab is now
    mov dh, taxiY
    mov bl, dl              ; BL,BH = the same position ...
    mov bh, dh
    call StepPos            ; ... one step further = the cell we want to enter

    ; ---- 2. what is in that cell? ----
    call IsOccupied         ; AL = C_xxx code of that cell
    cmp al, C_FREE
    je mv_go                ; empty road
    cmp al, C_BONUS
    je mv_bonus             ; bonus cash
    cmp al, C_FUEL
    je mv_fuel              ; fuel station
    cmp al, C_WALL
    je mv_stay              ; buildings and the city edge just stop you
    call Crash              ; anything else: tree, car or pedestrian
    jmp mv_stay             ; after a crash the cab stays where it is

    ; ---- 2a. bonus cash ----
mv_bonus:
    call CellIndex          ; SI = index of that cell
    mov cityMap[si], C_FREE ; the $ is taken away
    add score, PTS_BONUS    ; +10 points
    mov si, offset msgBonus ; SI = "BONUS CASH!  +10"
    mov ah, A_MSG_GOOD      ; AH = its colour (green)
    call SetMessage         ; show it in the side panel
    mov si, offset tuneBonus    ; "ka-ching"
    call PlayTune
    push bx                 ; keep the target cell (BX is used below)
    call PlaceBonus         ; a new $ appears somewhere else ... (BL,BH = where)
    call RedrawCell         ; ... and is drawn there
    pop bx                  ; BL,BH = the cell the cab drives into again
    jmp mv_go               ; and drive in like on a normal road

    ; ---- 2b. fuel station ----
mv_fuel:
    mov fuelLeft, FUEL_MAX  ; refuelling is free and costs no fuel
    mov si, offset msgFuel  ; "TANK FULL - FUEL REFILLED"
    mov ah, A_MSG_GOOD
    call SetMessage
    mov si, offset tuneFuel     ; rising notes: the tank fills up
    call PlayTune
    jmp mv_place            ; skip mv_go: this move burns no fuel

    ; ---- 2c. normal move: burn fuel ----
mv_go:
    dec fuelLeft            ; every move burns one unit
    cmp fuelLeft, LOW_FUEL
    jne mv_place            ; not exactly at the warning level: no warning
    mov si, offset msgLowFuel   ; exactly at the warning level: warn once
    mov ah, A_MSG_BAD       ; red text
    call SetMessage
    mov si, offset tuneLowFuel  ; two warning beeps
    call PlayTune

    ; ---- 3. move the cab and repaint both cells ----
mv_place:
    mov taxiX, bl           ; the new position
    mov taxiY, bh
    call RedrawCell         ; cab at the new cell
    mov bx, dx              ; BL,BH = the old position
    call RedrawCell         ; repaint the cell it left
    mov hudDirty, 1         ; fuel / score in the panel changed
    jmp mv_done
mv_stay:
    mov bx, dx              ; the cab did not move:
    call RedrawCell         ; just show its new direction
mv_done:
    pop si                  ; restore in reverse order
    pop dx
    pop bx
    pop ax
    ret
MoveTaxi endp

; ------------------------------------------------------------------------------
; Crash
;   Purpose : the active cab drove into a tree, a car or a pedestrian
;   Input   : AL = C_TREE, C_CAR or C_PERSON
;   Output  : none (all registers kept)
;   Calls   : PlayTune, SetMessage
;   Rules   : endless mode     -> game over (END_CRASH)
;             all other modes  -> a penalty that depends on the cab:
;                                 pedestrian -5, tree -4 / -2, car -2 / -3
;             While the cool-down runs (key held down against a tree, for
;             example) the cab is only blocked: one bump costs one penalty,
;             not ten.
;   Note    : the two cabs have different penalties: the yellow cab loses
;             more for trees, the red cab loses more for cars. CMP taxiType
;             chooses the right value.
; ------------------------------------------------------------------------------
Crash proc
    push ax                 ; save the registers we use
    push bx
    push si
    cmp gameMode, MODE_ENDLESS
    je cr_count             ; endless: every crash counts
    cmp crashCool, 0
    jne cr_quiet            ; still cooling down from the last crash

    ; ---- count the crash ----
cr_count:
    inc crashes             ; for the report at the end
    mov crashCool, CRASH_COOLDOWN   ; start the cool-down (counted in frames)
    mov si, offset tuneCrash    ; low buzz (SI gets the message below)
    call PlayTune
    cmp gameMode, MODE_ENDLESS
    jne cr_penalty          ; normal modes: points penalty
    mov gameOver, END_CRASH ; endless mode: one crash ends the game
    jmp cr_done

    ; ---- penalty: BX = points to take away, SI = message ----
cr_penalty:
    cmp al, C_PERSON
    jne cr_notPerson
    mov bx, PEN_PERSON      ; pedestrian: the same for both cabs
    mov si, offset msgHitPerson
    jmp cr_apply
cr_notPerson:
    cmp al, C_TREE
    jne cr_car              ; not a tree: then it was a car
    mov si, offset msgHitTree
    mov bx, PEN_TREE_RED    ; red cab: tree -2
    cmp taxiType, CAB_YELLOW
    jne cr_apply
    mov bx, PEN_TREE_YELLOW ; yellow cab: tree -4
    jmp cr_apply
cr_car:
    mov si, offset msgHitCar
    mov bx, PEN_CAR_RED     ; red cab: car -3
    cmp taxiType, CAB_YELLOW
    jne cr_apply
    mov bx, PEN_CAR_YELLOW  ; yellow cab: car -2
cr_apply:
    sub score, bx           ; take the points away (score can go below 0)
    mov ah, A_MSG_BAD       ; red text
    call SetMessage         ; SI = the crash message chosen above
cr_done:
    mov hudDirty, 1         ; score / message changed: redraw the panel
cr_quiet:
    pop si                  ; restore in reverse order
    pop bx
    pop ax
    ret
Crash endp

; ------------------------------------------------------------------------------
; TaxiAction
;   Purpose : the action key (SPACE, or ENTER for player 2)
;   Input   : none
;   Output  : none (all registers kept)
;   Calls   : DistToTaxi, SetMessage, ChooseDestination, SpawnPassenger,
;             PlayTune, CheckLevelUp
;   Rules   : cab empty -> pick up a passenger who stands NEXT to the cab
;                          (distance 1). The passenger gets a target, a new
;                          passenger appears somewhere else.
;             cab full  -> drop the passenger off if the cab stands ON the target:
;                          +10, +5 tip if it took at most 20 seconds,
;                          time attack +8 s, maybe a level up
;   Note    : the passengers are kept in PARALLEL ARRAYS: paX[i], paY[i]
;             and paOn[i] belong to passenger i. SI is the index i.
; ------------------------------------------------------------------------------
TaxiAction proc
    push ax                 ; save the registers we use
    push bx
    push cx
    push si
    cmp carrying, 0
    jne ta_drop             ; somebody is in the cab: try to drop off

    ; ---- pick up: is somebody standing right next to the cab? ----
    xor si, si              ; SI = passenger number 0..2
ta_look:
    cmp si, PASS_MAX
    jae ta_nobody           ; checked them all
    cmp paOn[si], 0
    je ta_nextPa            ; this slot is empty
    mov bl, paX[si]         ; BL,BH = where passenger SI stands
    mov bh, paY[si]
    call DistToTaxi         ; AX = |x - taxiX| + |y - taxiY|
    cmp ax, 1
    je ta_pick              ; right next to the cab
ta_nextPa:
    inc si                  ; the next passenger
    jmp ta_look
ta_nobody:
    mov si, offset msgNoOne ; "NOBODY NEXT TO YOUR CAB"
    mov ah, A_MSG_INFO
    call SetMessage
    mov si, offset tuneError    ; "uh-oh"
    call PlayTune
    jmp ta_done
ta_pick:
    mov paOn[si], 0         ; this passenger is not waiting any more ...
    mov carrying, 1         ; ... but sitting in the cab
    mov ax, gameSecs        ; remember when (for the tip)
    mov pickupSec, ax
    call ChooseDestination  ; dstX, dstY = where he wants to go
    call SpawnPassenger     ; somebody new starts waiting
    mov si, offset tunePick ; two rising notes
    call PlayTune
    mov si, offset msgPicked    ; "PASSENGER ON BOARD - GO!"
    mov ah, A_MSG_GOOD
    call SetMessage
    mov boardDirty, 1       ; passenger gone, target shown: redraw the city
    jmp ta_done

    ; ---- drop off: is the cab standing on the target? ----
ta_drop:
    mov al, taxiX           ; compare x ...
    cmp al, dstX
    jne ta_wrongPlace
    mov al, taxiY           ; ... and y with the target
    cmp al, dstY
    jne ta_wrongPlace
    mov carrying, 0         ; the cab is empty again
    add score, PTS_DROP     ; +10 points
    inc trips               ; trips of this player
    inc totalTrips          ; trips of both players (for the level)
    mov si, offset msgDropped
    mov bx, offset tuneDrop ; BX = the tune that goes with the message
    mov ax, gameSecs        ; AX = seconds the trip took
    sub ax, pickupSec
    cmp ax, TIP_SECONDS
    ja ta_noTip             ; too slow: no tip (JA = unsigned "above")
    add score, PTS_TIP      ; fast: +5 tip
    mov si, offset msgTip
    mov bx, offset tuneTip  ; a happier tune for a tip
ta_noTip:
    mov ah, A_MSG_GOOD
    call SetMessage         ; SI = "DROPPED OFF!" or "FAST DROP! ... TIP +5"
    mov si, bx              ; SI = the matching tune
    call PlayTune
    cmp gameMode, MODE_TIME
    jne ta_level
    add timeLeft, TA_DROP_TIME  ; time attack: more time on the clock
ta_level:
    call CheckLevelUp       ; every 3rd drop-off: level up
    mov boardDirty, 1       ; target gone: redraw the city
    jmp ta_done
ta_wrongPlace:
    mov si, offset msgNotHere   ; "THIS IS NOT THE TARGET"
    mov ah, A_MSG_INFO
    call SetMessage
    mov si, offset tuneError
    call PlayTune
ta_done:
    mov hudDirty, 1         ; the panel shows the new values
    pop si                  ; restore in reverse order
    pop cx
    pop bx
    pop ax
    ret
TaxiAction endp

; ------------------------------------------------------------------------------
; ChooseDestination
;   Purpose : choose the target of the passenger who just got in
;   Input   : none
;   Output  : none (dstX, dstY set, all registers kept)
;   Calls   : FindFreeCell, DistToTaxi
;   How     : random free cells until one is at least MIN_TRIP_DIST steps
;             away. After DEST_TRIES tries the last cell is taken anyway.
;   Note    : LOOP = "DEC CX, and jump if CX is not 0". So CX counts the
;             tries and the loop cannot run forever.
; ------------------------------------------------------------------------------
ChooseDestination proc
    push ax                 ; save the registers we use
    push bx
    push cx
    mov cx, DEST_TRIES      ; give up looking for a far cell after 40 tries
cd_try:
    call FindFreeCell       ; BL,BH = a random free cell
    call DistToTaxi         ; AX = its distance from the cab
    cmp ax, MIN_TRIP_DIST
    jae cd_ok               ; far enough
    loop cd_try             ; too close: CX - 1, try again while CX > 0
cd_ok:
    mov dstX, bl            ; this cell is the target
    mov dstY, bh
    pop cx                  ; restore in reverse order
    pop bx
    pop ax
    ret
ChooseDestination endp

; ------------------------------------------------------------------------------
; CheckLevelUp
;   Purpose : every TRIPS_PER_LEVEL drop-offs (of both players together)
;             the city gets busier
;   Input   : none
;   Output  : none (all registers kept)
;   Calls   : AddCar, SetMessage, PlayTune
;   Rules   : level + 1, one more car (at most NPC_MAX), traffic a bit
;             faster (at most every NPC_DELAY_MIN frames), career +15 s
;   Note    : "is totalTrips a multiple of 3?" = "is the remainder of
;             totalTrips / 3 zero?". DIV puts that remainder in DX.
; ------------------------------------------------------------------------------
CheckLevelUp proc
    push ax                 ; save the registers we use
    push bx
    push dx
    push si
    mov ax, totalTrips      ; AX = number to divide
    xor dx, dx              ; DX:AX / BX
    mov bx, TRIPS_PER_LEVEL ; BX = 3
    div bx                  ; DX = totalTrips mod 3 (the remainder)
    cmp dx, 0
    jne clu_done            ; not a multiple of 3: no level up
    inc gameLevel           ; level + 1
    cmp npcCount, NPC_MAX   ; one more car in town
    jae clu_faster          ; (unless the town is already full)
    call AddCar
clu_faster:
    cmp npcDelay, NPC_DELAY_MIN ; and the traffic moves a bit faster
    jbe clu_clock           ; already at the fastest speed
    dec npcDelay            ; fewer frames between two traffic moves = faster
clu_clock:
    cmp gameMode, MODE_CAREER
    jne clu_msg
    add timeLeft, LVL_TIME_BONUS    ; career mode: extra seconds
clu_msg:
    mov si, offset msgLevelUp   ; "LEVEL UP! MORE TRAFFIC"
    mov ah, A_MSG_GOOD
    call SetMessage
    mov si, offset tuneLevel    ; a little fanfare
    call PlayTune
clu_done:
    pop si                  ; restore in reverse order
    pop dx
    pop bx
    pop ax
    ret
CheckLevelUp endp

; ------------------------------------------------------------------------------
; SetMessage
;   Purpose : show a message in the side panel for about 3 seconds
;   Input   : SI = text, AH = colour
;   Output  : none (all registers kept). DrawHUD shows it, UpdateClock
;             counts msgTime down.
;   Note    : the message is not printed here. We only remember WHAT to
;             show (msgPtr = address of the text). DrawHUD prints it at the
;             next frame. This keeps all drawing in one place.
; ------------------------------------------------------------------------------
SetMessage proc
    push ax                 ; AL is used below: save AX
    mov msgPtr, si          ; address of the text
    mov msgAttr, ah         ; its colour
    mov msgTime, MSG_SECONDS    ; how long to show it
    mov al, curPlayer       ; in a duel the message gets a P1 / P2 tag
    mov msgOwner, al
    mov hudDirty, 1         ; redraw the panel at the next frame
    pop ax                  ; restore AX
    ret
SetMessage endp
