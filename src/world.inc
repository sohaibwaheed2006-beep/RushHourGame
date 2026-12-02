; ==============================================================================
;  world.inc  -  The city: map cells, traffic cars, passengers and bonus cash
;  Part of RUSH HOUR - CITY TAXI  (main file: RUSHHOUR.asm)
; ==============================================================================
;
;  WHAT THIS FILE DOES
;    Everything about the city itself: what is in a cell, moving the
;    traffic, and putting new cars, passengers and $ cash on free cells.
;
;  KEY IDEAS
;    * The map is 400 bytes (20 x 20):  index = y * 20 + x     (CellIndex)
;    * A cell is always passed as BL = x (column), BH = y (row).
;    * Things that move (cars, passengers, cabs) are NOT stored in the map,
;      they have their own arrays. IsOccupied checks the map first and then
;      every moving thing: that is the collision detection of the game.
;    * x - 1 at the left edge gives 255 (0FFh). One UNSIGNED compare
;      "x >= 20" therefore catches both edges at once.
;    * Random positions: try random cells until a free one is found.
;
;  PROCEDURES
;    MoveTraffic     moves every traffic car one step (turns when blocked)
;    AddCar          puts one more traffic car on a free cell
;    SpawnPassenger  fills the first empty passenger slot (if any)
;    PlaceBonus      puts a $ on a random free cell  ->  BL,BH = where
;    FindFreeCell    random empty road cell, at least 3 steps away from the cab
;    IsOccupied      what is at cell BL = x, BH = y ?   ->  AL = C_xxx code
;    CellIndex       BL = x, BH = y  ->  SI = y * 20 + x
;    StepPos         BL,BH = position, AL = direction  ->  BL,BH = next position
;    DistToTaxi      AX = |x - taxiX| + |y - taxiY|   for the cell BL = x, BH = y
; ==============================================================================

; ------------------------------------------------------------------------------
; MoveTraffic
;   Purpose : move every traffic car one step
;   Input   : none
;   Output  : none (all registers kept)
;   Calls   : Random, StepPos, IsOccupied, RedrawCell
;   Rules   : a car drives straight on, but turns at random 1 time in 6.
;             When the way ahead is blocked it tries a random new direction,
;             up to 4 times. Boxed in: it waits for the next move.
;   Note    : car i is npcX[i], npcY[i], npcDir[i] (parallel arrays of
;             bytes), so the same index SI works for all three.
; ------------------------------------------------------------------------------
MoveTraffic proc
    push ax                 ; save the registers we use
    push bx
    push cx
    push dx
    push si
    xor si, si              ; SI = car number i
mt_car:
    mov al, npcCount        ; AX = number of cars (a byte, so AH = 0)
    mov ah, 0
    cmp si, ax
    jae mt_done             ; all cars moved

    ; ---- a turn now and then, just like that ----
    mov bx, TURN_CHANCE     ; Random(6) = 0 -> 1 chance in 6
    call Random
    cmp ax, 0
    jne mt_tryAll           ; 5 times in 6: keep the direction
    mov bx, 4               ; new random direction 0..3
    call Random
    mov npcDir[si], al

    ; ---- find an open way (up to 4 tries) ----
mt_tryAll:
    mov cx, 4               ; CX = number of tries
mt_try:
    mov bl, npcX[si]        ; BL,BH = where car SI is now
    mov bh, npcY[si]
    mov al, npcDir[si]      ; AL = the way it is facing
    call StepPos            ; BL,BH = the cell ahead
    call IsOccupied         ; AL = what is there
    cmp al, C_FREE
    je mt_move              ; free road: go
    mov bx, 4               ; blocked: try another direction
    call Random
    mov npcDir[si], al
    loop mt_try             ; CX - 1, try again while CX > 0
    jmp mt_next             ; boxed in - wait for the next move

    ; ---- move the car and repaint both cells ----
mt_move:
    mov dl, npcX[si]        ; DL,DH = old position
    mov dh, npcY[si]
    mov npcX[si], bl        ; new position
    mov npcY[si], bh
    call RedrawCell         ; the car at its new cell
    mov bx, dx              ; BL,BH = the old position
    call RedrawCell         ; repaint the cell it left
mt_next:
    inc si                  ; the next car
    jmp mt_car
mt_done:
    pop si                  ; restore in reverse order
    pop dx
    pop cx
    pop bx
    pop ax
    ret
MoveTraffic endp

; ------------------------------------------------------------------------------
; AddCar
;   Purpose : put one more traffic car on a free cell
;   Input   : none
;   Output  : none (all registers kept). npcCount + 1.
;   Calls   : FindFreeCell, Random
; ------------------------------------------------------------------------------
AddCar proc
    push ax                 ; save the registers we use
    push bx
    push si
    call FindFreeCell       ; BL,BH = a free cell
    mov al, npcCount        ; SI = npcCount = number of the new car
    mov ah, 0
    mov si, ax
    mov npcX[si], bl        ; store its position in the arrays
    mov npcY[si], bh
    mov bx, 4               ; a random direction 0..3
    call Random
    mov npcDir[si], al
    inc npcCount            ; one car more
    pop si                  ; restore in reverse order
    pop bx
    pop ax
    ret
AddCar endp

; ------------------------------------------------------------------------------
; SpawnPassenger
;   Purpose : a new waiting passenger in the first empty slot (if any)
;   Input   : none
;   Output  : none (all registers kept)
;   Calls   : FindFreeCell
; ------------------------------------------------------------------------------
SpawnPassenger proc
    push bx                 ; save the registers we use
    push si
    xor si, si              ; SI = slot number 0..2
sp_find:
    cmp si, PASS_MAX
    jae sp_done             ; everybody is already waiting
    cmp paOn[si], 0
    je sp_found             ; an empty slot
    inc si                  ; look at the next slot
    jmp sp_find
sp_found:
    call FindFreeCell       ; BL,BH = where the passenger stands
    mov paX[si], bl         ; store the position ...
    mov paY[si], bh
    mov paOn[si], 1         ; ... and mark the slot as used
sp_done:
    pop si                  ; restore in reverse order
    pop bx
    ret
SpawnPassenger endp

; ------------------------------------------------------------------------------
; PlaceBonus
;   Purpose : put a $ on a random free cell
;   Input   : none
;   Output  : BL,BH = the cell (so the caller can draw it)
;   Calls   : FindFreeCell, CellIndex
; ------------------------------------------------------------------------------
PlaceBonus proc
    push si                 ; SI is used for the index
    call FindFreeCell       ; BL,BH = a free cell
    call CellIndex          ; SI = its index in the map
    mov cityMap[si], C_BONUS    ; the $ IS stored in the map (it does not move)
    pop si
    ret
PlaceBonus endp

; ------------------------------------------------------------------------------
; FindFreeCell
;   Purpose : find a random empty road cell for something new
;   Input   : none (spawnNoEdge = 1 keeps away from the 4 edge roads)
;   Output  : BL = x, BH = y
;   Calls   : Random, IsOccupied, DistToTaxi, NearOther
;   Rules   : the cell must be free road, not the current target, at least
;             SAFE_DIST (3) steps from the cab, and in a duel also away from
;             the other cab and its target. Otherwise: try another one.
; ------------------------------------------------------------------------------
FindFreeCell proc
    push ax                 ; save the registers we use
    push dx
ffc_try:
    mov bx, MAP_W           ; Random(20)
    call Random
    mov dl, al              ; DL = random x 0..19
    mov bx, MAP_H
    call Random
    mov dh, al              ; DH = random y 0..19
    mov bx, dx              ; BL = x, BH = y
    cmp spawnNoEdge, 0
    je ffc_check            ; edges allowed: skip the edge test
    cmp bl, 0               ; not on an edge road?
    je ffc_try
    cmp bl, MAP_W - 1
    je ffc_try
    cmp bh, 0
    je ffc_try
    cmp bh, MAP_H - 1
    je ffc_try
ffc_check:
    call IsOccupied         ; AL = what is in that cell
    cmp al, C_FREE
    jne ffc_try             ; something is there
    cmp carrying, 0         ; never on top of the current target
    je ffc_dist
    cmp bl, dstX
    jne ffc_dist
    cmp bh, dstY
    je ffc_try              ; that is the target: try again
ffc_dist:
    call DistToTaxi         ; AX = distance from the cab
    cmp ax, SAFE_DIST
    jb ffc_try              ; too close to the cab
    call NearOther          ; duel: keep away from the other cab and its target
    jc ffc_try              ; CF = 1: too close
    pop dx                  ; found one: restore and return BL,BH
    pop ax
    ret
FindFreeCell endp

; ------------------------------------------------------------------------------
; IsOccupied  -  the collision check
;   Purpose : what is at a cell?
;   Input   : BL = x, BH = y
;   Output  : AL = C_xxx code (BX is not changed)
;   Calls   : CellIndex, OtherSlot
;   Order   : 1. outside the city    -> C_WALL
;             2. map tile (building, tree, $, F)
;             3. the active cab      -> C_TAXI
;             4. the other cab (duel)-> C_CAR
;             5. a traffic car       -> C_CAR
;             6. a waiting passenger -> C_PERSON
;             7. nothing             -> C_FREE
;   Note    : this is the COLLISION DETECTION of the game. Every move of a
;             cab or a car asks IsOccupied first.
; ------------------------------------------------------------------------------
IsOccupied proc
    push cx                 ; save the registers we use
    push si

    ; ---- 1. outside the city? ----
    cmp bl, MAP_W           ; unsigned compare also catches -1 (= 255)
    jae io_wall
    cmp bh, MAP_H
    jae io_wall

    ; ---- 2. the map tile ----
    call CellIndex          ; SI = y * 20 + x
    mov al, cityMap[si]     ; AL = the tile code in that cell
    cmp al, C_FREE
    jne io_done             ; building, tree, bonus or fuel

    ; ---- 3. the active cab ----
    cmp bl, taxiX
    jne io_other
    cmp bh, taxiY
    jne io_other
    mov al, C_TAXI          ; the active cab is standing there
    jmp io_done

    ; ---- 4. duel: the other cab is in the way like a car ----
io_other:
    cmp numPlayers, 2
    jne io_cars             ; single player: there is no other cab
    call OtherSlot          ; SI = the other player's save slot
    cmp bl, [si+PO_X]       ; base + displacement: field PO_X of that block
    jne io_cars
    cmp bh, [si+PO_Y]
    jne io_cars
    mov al, C_CAR           ; the other cab blocks like a car
    jmp io_done

    ; ---- 5. traffic cars ----
io_cars:
    mov cl, npcCount        ; CX = number of cars
    mov ch, 0
    xor si, si              ; SI = car number 0
    jcxz io_people          ; no cars: skip the loop (JCXZ = jump if CX = 0)
io_carLoop:
    cmp bl, npcX[si]
    jne io_carNext
    cmp bh, npcY[si]
    jne io_carNext
    mov al, C_CAR           ; car SI is in that cell
    jmp io_done
io_carNext:
    inc si                  ; the next car
    loop io_carLoop

    ; ---- 6. waiting passengers ----
io_people:
    xor si, si              ; SI = passenger slot 0
    mov cx, PASS_MAX        ; 3 slots to check
io_paLoop:
    cmp paOn[si], 0
    je io_paNext            ; empty slot
    cmp bl, paX[si]
    jne io_paNext
    cmp bh, paY[si]
    jne io_paNext
    mov al, C_PERSON        ; a passenger stands there
    jmp io_done
io_paNext:
    inc si                  ; the next slot
    loop io_paLoop

    ; ---- 7. nothing there ----
    mov al, C_FREE
    jmp io_done
io_wall:
    mov al, C_WALL          ; outside the city counts as a wall
io_done:
    pop si                  ; restore in reverse order
    pop cx
    ret
IsOccupied endp

; ------------------------------------------------------------------------------
; CellIndex
;   Purpose : position in the 2D map -> index in the 1D array cityMap
;   Input   : BL = x, BH = y
;   Output  : SI = y * 20 + x
;   Note    : MUL AH (an 8-bit MUL) multiplies AL by AH and puts the 16-bit
;             result in AX. The biggest result is 19 * 20 = 380, which does
;             not fit in one byte, so we need the whole AX.
; ------------------------------------------------------------------------------
CellIndex proc
    push ax                 ; AX is used for the calculation
    mov al, bh              ; AL = y
    mov ah, MAP_W           ; AH = 20
    mul ah                  ; AX = AL * AH = y * 20
    add al, bl              ; AX = AX + x  (16-bit add done in two parts:
    adc ah, 0               ;   ADC adds the carry of the low byte to AH)
    mov si, ax              ; SI = the index
    pop ax
    ret
CellIndex endp

; ------------------------------------------------------------------------------
; StepPos
;   Purpose : the next cell in a direction
;   Input   : BL,BH = position, AL = direction
;   Output  : BL,BH = position one step further
;             (x + dirDX[dir], y + dirDY[dir]; may leave the city)
;   Note    : a LOOK-UP TABLE replaces 4 IF's. dirDX = 0, 1, 0, -1 and
;             dirDY = -1, 0, 1, 0 for up, right, down, left.
; ------------------------------------------------------------------------------
StepPos proc
    push ax                 ; save the registers we use
    push si
    mov ah, 0               ; SI = direction = index into the tables
    mov si, ax
    add bl, dirDX[si]       ; x = x + dirDX[dir]   (-1, 0 or +1)
    add bh, dirDY[si]       ; y = y + dirDY[dir]
    pop si                  ; restore in reverse order
    pop ax
    ret
StepPos endp

; ------------------------------------------------------------------------------
; DistToTaxi
;   Purpose : how many steps a cell is away from the active cab
;   Input   : BL = x, BH = y
;   Output  : AX = |x - taxiX| + |y - taxiY|
;   Note    : |a - b| without IF/ELSE: subtract; if it borrowed (CF = 1) the
;             result is negative, and NEG turns it positive.
; ------------------------------------------------------------------------------
DistToTaxi proc
    push cx                 ; CL is used for dy
    mov al, bl
    sub al, taxiX           ; AL = x - taxiX
    jnc dt_x                ; no borrow: already positive
    neg al                  ; negative: make it positive
dt_x:
    mov cl, bh
    sub cl, taxiY           ; CL = y - taxiY
    jnc dt_y                ; no borrow: already positive
    neg cl                  ; negative: make it positive
dt_y:
    add al, cl              ; AX = |dx| + |dy|
    mov ah, 0               ; the result is a byte: clear the high half
    pop cx
    ret
DistToTaxi endp
