; ==============================================================================
;  gameloop.inc  -  Game loop: one game from the start to game over
;  Part of RUSH HOUR - CITY TAXI  (main file: RUSHHOUR.asm)
; ==============================================================================
;
;  WHAT THIS FILE DOES
;    RunGame is the heart of the game. It repeats one "frame" again and
;    again until the game is over:
;        cool-down -> clock -> keyboard -> traffic -> redraw -> rules -> wait
;
;  KEY IDEAS
;    * The keyboard is read WITHOUT waiting: INT 16h / AH = 01h only looks
;      whether a key is there (ZF = 1: no key). Only then AH = 00h takes it.
;      So the game keeps running while nobody presses a key.
;    * The clock: INT 21h / AH = 2Ch gives the time (DH = seconds,
;      DL = hundredths). When DH changes, one game second has passed.
;    * The frame delay: INT 15h / AH = 86h waits CX:DX microseconds (40 ms).
;    * "Dirty flags" (boardDirty, hudDirty): parts of the screen are only
;      redrawn when something has changed. That keeps the game fast.
;
;  PROCEDURES
;    RunGame      one complete game, frame by frame, until game over
;    ResetGame    fresh city, trees, cash, traffic and passengers
;    CoolDown     counts the crash cool-down of every player down by one frame
;    CoolOne      one frame less of crash cool-down for the active player
;    UpdateClock  when the real-time second changes, count one game second
;    HandleInput  handles the waiting keys (up to 4 per frame), never waits
;    DoKey        one key (AH = scan code, AL = ASCII)
;    CheckRules   decides whether the shift is over
;    CheckStall   duel: the active cab stops for good when its tank is empty
;    PauseGame    waits for P (resume) or ESC (end the shift)
;    FrameDelay   about 40 ms between frames (BIOS wait)
; ==============================================================================

; ------------------------------------------------------------------------------
; RunGame
;   Purpose : one complete game (a "shift") from the start to game over
;   Input   : none (mode, cab, names and numPlayers are already set)
;   Output  : none (all registers kept). gameOver = END_xxx at the end.
;   Calls   : ResetGame, DrawGameScreen, DrawBoard, DrawHUD, FlushKeys,
;             CoolDown, UpdateClock, HandleInput, MoveTraffic, CheckRules,
;             FrameDelay, ShowGameOverBanner
;   Steps   : 1. prepare the game and draw the whole screen once
;             2. every frame: cool-down, clock, keys, traffic (every
;                npcDelay frames), redraw what changed, rules, wait 40 ms
;             3. game over: draw the last picture and the game over box
; ------------------------------------------------------------------------------
RunGame proc
    push ax                 ; save the registers we use
    push bx
    push cx
    push dx
    push si

    ; ---- 1. prepare ----
    call ResetGame          ; fresh city, players, traffic, passengers
    call DrawGameScreen     ; frames, labels, legend (never change)
    call DrawBoard          ; the city
    call DrawHUD            ; the values in the side panel
    call FlushKeys          ; forget keys pressed before the game

    ; ---- 2. the frame loop ----
rg_loop:
    call CoolDown           ; crash cool-down runs out frame by frame
    call UpdateClock        ; count the seconds, blink the targets
    call HandleInput        ; keys -> drive, pick up, pause ...
    cmp gameOver, 0
    jne rg_over             ; ESC was pressed
    inc frameCount          ; traffic moves only every npcDelay frames
    mov al, frameCount
    cmp al, npcDelay
    jb rg_draw
    mov frameCount, 0
    call MoveTraffic
rg_draw:
    cmp boardDirty, 0       ; whole city changed? (passenger picked up ...)
    je rg_hud
    call DrawBoard
    mov boardDirty, 0
rg_hud:
    cmp hudDirty, 0         ; side panel values changed?
    je rg_rules
    call DrawHUD
    mov hudDirty, 0
rg_rules:
    call CheckRules         ; time up, broke, out of fuel?
    cmp gameOver, 0
    jne rg_over
    call FrameDelay         ; wait 40 ms
    jmp rg_loop

    ; ---- 3. game over ----
rg_over:
    call DrawBoard
    call DrawHUD
    call ShowGameOverBanner ; waits for ENTER or ESC

    pop si                  ; restore the registers (reverse order)
    pop dx
    pop cx
    pop bx
    pop ax
    ret
RunGame endp

; ------------------------------------------------------------------------------
; ResetGame
;   Purpose : prepare a new game
;   Input   : none
;   Output  : none (all registers kept)
;   Calls   : SelectPlayer, FindFreeCell, CellIndex, PlaceBonus, AddCar,
;             SpawnPassenger
;   Steps   : 1. a fresh copy of the city map
;             2. player 1 starts top-left; in a duel player 2 is made as a
;                copy of player 1 with its own cab, corner and name
;             3. level, clock and counters back to the start
;             4. difficulty: traffic speed and the time on the clock
;             5. trees, $ bonus cash, traffic cars and passengers
;             6. start counting seconds from now
; ------------------------------------------------------------------------------
ResetGame proc
    push ax
    push bx
    push cx
    push dx
    push si
    push di

    ; ---- 1. fresh city ----
    mov al, 0               ; player 1 is the active player
    call SelectPlayer
    mov si, offset cityTemplate ; copy the clean city into cityMap
    mov di, offset cityMap      ; (REP MOVSB copies DS:SI -> ES:DI, ES = DS)
    mov cx, MAP_SIZE
    rep movsb

    ; ---- 2. player 1: top-left corner, facing right ----
    mov taxiX, 0
    mov taxiY, 0
    mov taxiDir, DIR_RIGHT
    mov fuelLeft, FUEL_MAX
    mov score, START_SCORE
    mov crashCool, 0
    mov stalled, 0
    mov trips, 0
    mov crashes, 0
    mov totalTrips, 0
    mov msgRow, ROW_MSG
    cmp numPlayers, 2
    jne rst_level

    ; ---- 2b. duel: player 2 = a copy of player 1 with its own cab, corner, name ----
    mov msgRow, R2_MSG
    mov si, offset taxiX    ; player 1's block -> p1Save
    mov di, offset p1Save
    mov cx, PL_SIZE
    rep movsb
    mov taxiX, MAP_W - 1    ; change it: bottom-right corner, facing left
    mov taxiY, MAP_H - 1
    mov taxiDir, DIR_LEFT
    mov taxiType, CAB_RED
    mov al, cabAttr2
    mov taxiAttr, al
    mov destAttr, A_DEST_P2
    mov si, offset name2    ; player 2's name
    mov di, offset playerName
    mov cx, NAME_LEN
    rep movsb
    mov si, offset taxiX    ; that is player 2's block -> p2Save
    mov di, offset p2Save
    mov cx, PL_SIZE
    rep movsb
    mov si, offset p1Save   ; and player 1 is active again
    mov di, offset taxiX
    mov cx, PL_SIZE
    rep movsb

    ; ---- 3. level, clock and counters ----
rst_level:
    mov gameLevel, 1
    mov gameSecs, 0
    mov carrying, 0
    mov gameOver, 0
    mov frameCount, 0
    mov msgTime, 0
    mov npcCount, 0
    mov boardDirty, 0
    mov hudDirty, 0
    xor si, si              ; nobody is waiting yet: paOn[0..2] = 0
rst_clearPa:
    mov paOn[si], 0
    inc si
    cmp si, PASS_MAX
    jb rst_clearPa

    ; ---- 4. difficulty settings (BX = difficulty = table index) ----
    mov bl, difficulty
    mov bh, 0
    mov al, diffDelay[bx]   ; traffic speed
    mov npcDelay, al
    mov timeLeft, TA_START_TIME ; time attack: always 40 s
    cmp gameMode, MODE_TIME
    je rst_trees
    shl bx, 1               ; diffTime is a WORD table: index * 2
    mov ax, diffTime[bx]
    mov timeLeft, ax
    shr bx, 1               ; back to the byte index

    ; ---- 5. trees, cash, cars, passengers ----
rst_trees:
    mov cl, diffTrees[bx]   ; CX = number of trees
    mov ch, 0
    mov spawnNoEdge, 1      ; trees stay off the narrow edge roads
rst_treeLoop:
    push bx                 ; FindFreeCell returns in BX: keep the index
    call FindFreeCell       ; BL,BH = a free cell
    call CellIndex          ; SI = its index in the map
    mov cityMap[si], C_TREE
    pop bx
    loop rst_treeLoop
    mov spawnNoEdge, 0
    mov cx, BONUS_COUNT
rst_bonusLoop:
    push bx
    call PlaceBonus         ; one $ on a free cell
    pop bx
    loop rst_bonusLoop
    mov cl, diffCars[bx]    ; CX = number of traffic cars
    mov ch, 0
rst_carLoop:
    call AddCar
    loop rst_carLoop
    mov cx, PASS_MAX
rst_paLoop:
    call SpawnPassenger
    loop rst_paLoop

    ; ---- 6. start counting seconds from now ----
    mov ah, 2Ch             ; DOS get time: DH = seconds
    int 21h
    mov lastSec, dh
    pop di
    pop si
    pop dx
    pop cx
    pop bx
    pop ax
    ret
ResetGame endp

; ------------------------------------------------------------------------------
; CoolDown
;   Purpose : count the crash cool-down of every player down by one frame
;   Input   : none
;   Output  : none (all registers kept). Player 1 is active afterwards.
;   Calls   : SelectPlayer, CoolOne
; ------------------------------------------------------------------------------
CoolDown proc
    push ax
    cmp numPlayers, 2
    jne cdn_one
    mov al, 1               ; duel: player 2 first ...
    call SelectPlayer
    call CoolOne
    mov al, 0               ; ... then player 1
    call SelectPlayer
cdn_one:
    call CoolOne
    pop ax
    ret
CoolDown endp

; ------------------------------------------------------------------------------
; CoolOne
;   Purpose : one frame less of crash cool-down for the active player
;   Input   : none
;   Output  : none (crashCool - 1, but never below 0)
; ------------------------------------------------------------------------------
CoolOne proc
    cmp crashCool, 0
    je col_done
    dec crashCool
col_done:
    ret
CoolOne endp

; ------------------------------------------------------------------------------
; UpdateClock
;   Purpose : the game clock. Also makes the targets blink.
;   Input   : none
;   Output  : none (all registers kept)
;   Calls   : RedrawTargets
;   Steps   : 1. read the time: DH = seconds, DL = hundredths of a second
;             2. blink: first half of a second = colour 0, second half =
;                colour 1. When that changes, repaint the targets.
;             3. when DH is a new second: one game second more, the message
;                timer and the clock count down one second
; ------------------------------------------------------------------------------
UpdateClock proc
    push ax
    push cx
    push dx

    ; ---- 1. read the time ----
    mov ah, 2Ch             ; DOS get time: DH = seconds, DL = 1/100 s
    int 21h

    ; ---- 2. blinking targets ----
    mov al, 0               ; AL = 0 in the first half second ...
    cmp dl, 50
    jb uc_phase
    mov al, 1               ; ... 1 in the second half
uc_phase:
    cmp al, blinkOn
    je uc_second            ; no change
    mov blinkOn, al
    call RedrawTargets

    ; ---- 3. a new second? ----
uc_second:
    cmp dh, lastSec
    je uc_done              ; still the same second
    mov lastSec, dh
    inc gameSecs
    mov hudDirty, 1         ; the time in the panel must be redrawn
    cmp msgTime, 0          ; the message stays one second less
    je uc_timer
    dec msgTime
uc_timer:
    cmp gameMode, MODE_ENDLESS
    je uc_done              ; endless mode has no clock
    cmp timeLeft, 0
    je uc_done              ; never below 0
    dec timeLeft
uc_done:
    pop dx
    pop cx
    pop ax
    ret
UpdateClock endp

; ------------------------------------------------------------------------------
; HandleInput
;   Purpose : handle the keys that are waiting, without ever waiting
;   Input   : none
;   Output  : none (all registers kept)
;   Calls   : DoKey
;   How     : up to KEYS_PER_FRAME (4) keys per frame, so in a duel both
;             players get their turn in the same frame
; ------------------------------------------------------------------------------
HandleInput proc
    push ax
    push cx
    mov cx, KEYS_PER_FRAME
hi_next:
    mov ah, 01h             ; INT 16h, AH = 01h: is a key waiting?
    int 16h
    jz hi_done              ; ZF = 1: no key -> continue the game
    mov ah, 00h             ; INT 16h, AH = 00h: take it
    int 16h                 ;   AH = scan code, AL = ASCII
    call DoKey
    cmp gameOver, 0
    jne hi_done             ; ESC: stop here
    loop hi_next
hi_done:
    pop cx
    pop ax
    ret
HandleInput endp

; ------------------------------------------------------------------------------
; DoKey
;   Purpose : react to one key
;   Input   : AH = scan code, AL = ASCII code
;   Output  : none (all registers kept)
;   Calls   : SelectPlayer, MoveTaxi, TaxiAction, PauseGame, SetMessage
;   Keys    : W A S D + SPACE  -> player 1
;             arrows  + ENTER  -> player 2 in a duel
;                                 (alone, the arrows drive player 1 too)
;             P pause, M sound on/off, ESC end the game
; ------------------------------------------------------------------------------
DoKey proc
    push ax
    push bx
    push si

    ; ---- arrow keys: recognised by their scan code in AH ----
    mov bl, DIR_UP          ; BL = direction of the key
    cmp ah, SC_UP
    je dk_arrow
    mov bl, DIR_RIGHT
    cmp ah, SC_RIGHT
    je dk_arrow
    mov bl, DIR_DOWN
    cmp ah, SC_DOWN
    je dk_arrow
    mov bl, DIR_LEFT
    cmp ah, SC_LEFT
    je dk_arrow

    ; ---- other keys: recognised by their ASCII code in AL ----
    cmp al, K_ESC
    je dk_quit
    cmp al, K_SPACE
    je dk_space
    cmp al, K_ENTER
    je dk_enter
    or al, 20h              ; letters -> lower case (bit 5 = 1), so W = w
    mov bl, DIR_UP
    cmp al, 'w'
    je dk_wasd
    mov bl, DIR_RIGHT
    cmp al, 'd'
    je dk_wasd
    mov bl, DIR_DOWN
    cmp al, 's'
    je dk_wasd
    mov bl, DIR_LEFT
    cmp al, 'a'
    je dk_wasd
    cmp al, 'p'
    je dk_pause
    cmp al, 'm'
    je dk_sound
    jmp dk_done             ; any other key: ignore it

    ; ---- drive: BL = direction, BH = player ----
dk_arrow:
    mov bh, 0               ; arrows: player 1 when alone ...
    cmp numPlayers, 2
    jne dk_move
    mov bh, 1               ; ... player 2 in a duel
    jmp dk_move
dk_wasd:
    mov bh, 0               ; W A S D: always player 1
dk_move:
    mov al, bh
    call SelectPlayer       ; that player becomes the active one
    cmp stalled, 0          ; a cab without fuel cannot move
    jne dk_done
    mov al, bl
    call MoveTaxi
    jmp dk_done

    ; ---- pick up / drop off: SPACE = player 1, ENTER = player 2 ----
dk_enter:
    cmp numPlayers, 2
    jne dk_done             ; ENTER does nothing in single player
    mov al, 1
    jmp dk_act
dk_space:
    mov al, 0
dk_act:
    call SelectPlayer
    cmp stalled, 0
    jne dk_done
    call TaxiAction
    jmp dk_done

    ; ---- pause, sound, quit ----
dk_pause:
    call PauseGame
    jmp dk_done
dk_sound:
    xor soundOn, 1          ; 1 -> 0 -> 1 ... (XOR with 1 flips bit 0)
    mov si, offset msgSoundOn
    cmp soundOn, 0
    jne dk_soundMsg
    mov si, offset msgSoundOff
dk_soundMsg:
    mov ah, A_MSG_INFO
    call SetMessage
    jmp dk_done
dk_quit:
    mov gameOver, END_QUIT
dk_done:
    pop si
    pop bx
    pop ax
    ret
DoKey endp

; ------------------------------------------------------------------------------
; CheckRules
;   Purpose : decide whether the game is over (sets gameOver = END_xxx)
;   Input   : none
;   Output  : none (all registers kept)
;   Calls   : SelectPlayer, CheckStall, OtherSlot
;   Rules   : single player: score < 0 -> broke, fuel 0 -> out of fuel,
;                            clock 0 -> time up (not in endless mode)
;             duel: an empty tank only stalls that cab. Both stalled ->
;                   out of fuel, clock 0 -> time up.
; ------------------------------------------------------------------------------
CheckRules proc
    cmp gameOver, 0
    jne cru_done            ; already over
    cmp numPlayers, 2
    je cru_duel

    ; ---- single player ----
    cmp score, 0
    jge cru_fuel            ; signed: score >= 0 is fine
    mov gameOver, END_BROKE
    jmp cru_done
cru_fuel:
    cmp fuelLeft, 0
    jne cru_time
    mov gameOver, END_FUEL
    jmp cru_done
cru_time:
    cmp gameMode, MODE_ENDLESS
    je cru_done             ; endless mode: no clock
    cmp timeLeft, 0
    jne cru_done
    mov gameOver, END_TIME
    jmp cru_done

    ; ---- duel: an empty tank stalls that cab, the clock decides ----
cru_duel:
    push ax
    push si
    mov al, 1               ; check player 2 ...
    call SelectPlayer
    call CheckStall
    mov al, 0               ; ... and player 1
    call SelectPlayer
    call CheckStall
    cmp stalled, 0          ; both cabs stalled -> nothing left to play
    je cru_clock
    call OtherSlot          ; SI = player 2's save slot
    cmp byte ptr [si+PO_STALL], 0
    je cru_clock
    mov gameOver, END_FUEL
    jmp cru_duelEnd
cru_clock:
    cmp timeLeft, 0
    jne cru_duelEnd
    mov gameOver, END_TIME
cru_duelEnd:
    pop si
    pop ax
cru_done:
    ret
CheckRules endp

; ------------------------------------------------------------------------------
; CheckStall
;   Purpose : duel: the active cab stops for good when its tank is empty
;   Input   : none
;   Output  : none (all registers kept). stalled = 1 and a message.
;   Calls   : SetMessage
; ------------------------------------------------------------------------------
CheckStall proc
    push ax
    push si
    cmp stalled, 0
    jne cst_done            ; already stalled
    cmp fuelLeft, 0
    jne cst_done            ; still fuel in the tank
    mov stalled, 1
    mov si, offset msgStalled
    mov ah, A_MSG_BAD
    call SetMessage
cst_done:
    pop si
    pop ax
    ret
CheckStall endp

; ------------------------------------------------------------------------------
; PauseGame
;   Purpose : stop the game until P (resume) or ESC (end the shift)
;   Input   : none
;   Output  : none (all registers kept). ESC sets gameOver = END_QUIT.
;   Calls   : PrintStr, WaitKey
; ------------------------------------------------------------------------------
PauseGame proc
    push ax
    push bx
    push cx
    push dx
    push si
    mov si, offset msgPaused    ; show "PAUSED" in the message line
    mov dh, msgRow
    mov dl, LABEL_COL
    mov bl, A_MSG_PAUSE
    mov cl, MSG_WIDTH
    call PrintStr
pg_key:
    call WaitKey            ; here we DO wait: the game stands still
    cmp al, K_ESC
    je pg_quit
    or al, 20h              ; lower case
    cmp al, 'p'
    je pg_resume
    jmp pg_key
pg_quit:
    mov gameOver, END_QUIT
pg_resume:
    mov ah, 2Ch             ; restart the second counter, so the time
    int 21h                 ; of the pause is not taken from the clock
    mov lastSec, dh
    mov hudDirty, 1
    pop si
    pop dx
    pop cx
    pop bx
    pop ax
    ret
PauseGame endp

; ------------------------------------------------------------------------------
; FrameDelay
;   Purpose : wait about 40 ms between two frames (about 25 frames per second)
;   Input   : none
;   Output  : none (all registers kept)
;   How     : INT 15h, AH = 86h waits CX:DX microseconds; 40000 fits in DX
; ------------------------------------------------------------------------------
FrameDelay proc
    push ax
    push cx
    push dx
    mov ah, 86h
    mov cx, 0               ; CX:DX = 0:40000 microseconds
    mov dx, FRAME_US
    int 15h
    pop dx
    pop cx
    pop ax
    ret
FrameDelay endp
