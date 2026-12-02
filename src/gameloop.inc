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
;             FrameDelay, ShowGameOverBanner, PlayTune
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
    mov si, offset tuneStart    ; "beep ... beep ... GO!"
    call PlayTune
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
    jb rg_draw              ; not yet: skip the traffic this frame
    mov frameCount, 0       ; start counting again
    call MoveTraffic        ; every car drives one cell
rg_draw:
    cmp boardDirty, 0       ; whole city changed? (passenger picked up ...)
    je rg_hud
    call DrawBoard          ; yes: draw the whole city again
    mov boardDirty, 0       ; and clear the flag
rg_hud:
    cmp hudDirty, 0         ; side panel values changed?
    je rg_rules
    call DrawHUD            ; yes: draw the panel again
    mov hudDirty, 0         ; and clear the flag
rg_rules:
    call CheckRules         ; time up, broke, out of fuel?
    cmp gameOver, 0
    jne rg_over             ; one of the rules ended the game
    call FrameDelay         ; wait 40 ms
    jmp rg_loop             ; and the next frame

    ; ---- 3. game over ----
rg_over:
    call DrawBoard          ; the final picture of the city ...
    call DrawHUD            ; ... and of the panel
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
;   Note    : REP MOVSB copies CX bytes from DS:SI to ES:DI, one byte at a
;             time, and moves SI and DI forward. It is a block copy in ONE
;             instruction (a string instruction with the REP prefix).
; ------------------------------------------------------------------------------
ResetGame proc
    push ax                 ; save the registers we use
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
    mov cx, MAP_SIZE        ; CX = 400 bytes (20 x 20 cells)
    rep movsb               ; copy them all

    ; ---- 2. player 1: top-left corner, facing right ----
    mov taxiX, 0            ; column 0
    mov taxiY, 0            ; row 0
    mov taxiDir, DIR_RIGHT
    mov fuelLeft, FUEL_MAX  ; full tank
    mov score, START_SCORE  ; 20 points of fare money
    mov crashCool, 0        ; no crash cool-down
    mov stalled, 0          ; the cab can drive
    mov trips, 0            ; counters for the report
    mov crashes, 0
    mov totalTrips, 0
    mov msgRow, ROW_MSG     ; where messages appear (single player layout)
    cmp numPlayers, 2
    jne rst_level           ; single player: skip the duel part

    ; ---- 2b. duel: player 2 = a copy of player 1 with its own cab, corner, name ----
    mov msgRow, R2_MSG      ; the duel panel has its message line elsewhere
    mov si, offset taxiX    ; player 1's block -> p1Save
    mov di, offset p1Save
    mov cx, PL_SIZE         ; CX = size of one player block
    rep movsb
    mov taxiX, MAP_W - 1    ; change it: bottom-right corner, facing left
    mov taxiY, MAP_H - 1
    mov taxiDir, DIR_LEFT
    mov taxiType, CAB_RED   ; player 2 drives the red cab
    mov al, cabAttr2        ; its colour
    mov taxiAttr, al
    mov destAttr, A_DEST_P2 ; colour of player 2's blinking target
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
    mov gameLevel, 1        ; everything back to the start values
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
    mov paOn[si], 0         ; slot SI is empty
    inc si
    cmp si, PASS_MAX
    jb rst_clearPa          ; until all 3 slots are cleared

    ; ---- 4. difficulty settings (BX = difficulty = table index) ----
    mov bl, difficulty      ; BX = 0, 1 or 2
    mov bh, 0
    mov al, diffDelay[bx]   ; traffic speed
    mov npcDelay, al
    mov timeLeft, TA_START_TIME ; time attack: always 40 s
    cmp gameMode, MODE_TIME
    je rst_trees
    shl bx, 1               ; diffTime is a WORD table: index * 2
    mov ax, diffTime[bx]    ; AX = seconds for this difficulty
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
    mov cityMap[si], C_TREE ; plant a tree there
    pop bx                  ; BX = difficulty index again
    loop rst_treeLoop       ; CX - 1, again until CX = 0
    mov spawnNoEdge, 0      ; the rest may use the edge roads
    mov cx, BONUS_COUNT     ; how many $ to place
rst_bonusLoop:
    push bx
    call PlaceBonus         ; one $ on a free cell
    pop bx
    loop rst_bonusLoop
    mov cl, diffCars[bx]    ; CX = number of traffic cars
    mov ch, 0
rst_carLoop:
    call AddCar             ; one more car in town
    loop rst_carLoop
    mov cx, PASS_MAX        ; 3 passengers
rst_paLoop:
    call SpawnPassenger     ; one passenger starts waiting
    loop rst_paLoop

    ; ---- 6. start counting seconds from now ----
    mov ah, 2Ch             ; DOS get time: DH = seconds
    int 21h
    mov lastSec, dh         ; UpdateClock compares with this second
    pop di                  ; restore in reverse order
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
    push ax                 ; AL is used for the player number
    cmp numPlayers, 2
    jne cdn_one             ; single player: only the active player
    mov al, 1               ; duel: player 2 first ...
    call SelectPlayer
    call CoolOne
    mov al, 0               ; ... then player 1
    call SelectPlayer
cdn_one:
    call CoolOne            ; the active player (player 1)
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
    je col_done             ; already 0: nothing to do
    dec crashCool           ; one frame less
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
;   Note    : we do not count frames to measure time (frames can be slower
;             on a slow PC). We read the REAL clock from DOS instead.
; ------------------------------------------------------------------------------
UpdateClock proc
    push ax                 ; save the registers we use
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
    mov blinkOn, al         ; remember the new phase
    call RedrawTargets      ; and repaint the targets in the other colour

    ; ---- 3. a new second? ----
uc_second:
    cmp dh, lastSec
    je uc_done              ; still the same second
    mov lastSec, dh         ; a new second has started
    inc gameSecs            ; seconds played (for the tip and the report)
    mov hudDirty, 1         ; the time in the panel must be redrawn
    cmp msgTime, 0          ; the message stays one second less
    je uc_timer
    dec msgTime
uc_timer:
    cmp gameMode, MODE_ENDLESS
    je uc_done              ; endless mode has no clock
    cmp timeLeft, 0
    je uc_done              ; never below 0
    dec timeLeft            ; one second less on the clock
uc_done:
    pop dx                  ; restore in reverse order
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
    push ax                 ; save the registers we use
    push cx
    mov cx, KEYS_PER_FRAME  ; CX = at most 4 keys this frame
hi_next:
    mov ah, 01h             ; INT 16h, AH = 01h: is a key waiting?
    int 16h
    jz hi_done              ; ZF = 1: no key -> continue the game
    mov ah, 00h             ; INT 16h, AH = 00h: take it
    int 16h                 ;   AH = scan code, AL = ASCII
    call DoKey              ; react to this key
    cmp gameOver, 0
    jne hi_done             ; ESC: stop here
    loop hi_next            ; the next waiting key (CX - 1)
hi_done:
    pop cx                  ; restore in reverse order
    pop ax
    ret
HandleInput endp

; ------------------------------------------------------------------------------
; DoKey
;   Purpose : react to one key
;   Input   : AH = scan code, AL = ASCII code
;   Output  : none (all registers kept)
;   Calls   : SelectPlayer, MoveTaxi, TaxiAction, PauseGame, SetMessage,
;             PlayTone
;   Keys    : W A S D + SPACE  -> player 1
;             arrows  + ENTER  -> player 2 in a duel
;                                 (alone, the arrows drive player 1 too)
;             P pause, M sound on/off, ESC end the game
;   Note    : OR AL, 20h makes a letter lower case. In ASCII 'A' = 41h and
;             'a' = 61h: the only difference is bit 5 (20h). Setting it
;             means "W" and "w" are handled the same way.
; ------------------------------------------------------------------------------
DoKey proc
    push ax                 ; save the registers we use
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
    je dk_quit              ; ESC = end the game
    cmp al, K_SPACE
    je dk_space             ; SPACE = player 1 pick up / drop off
    cmp al, K_ENTER
    je dk_enter             ; ENTER = player 2 pick up / drop off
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
    je dk_pause             ; P = pause
    cmp al, 'm'
    je dk_sound             ; M = sound on / off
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
    mov al, bh              ; AL = player number
    call SelectPlayer       ; that player becomes the active one
    cmp stalled, 0          ; a cab without fuel cannot move
    jne dk_done
    mov al, bl              ; AL = direction
    call MoveTaxi           ; drive one cell
    jmp dk_done

    ; ---- pick up / drop off: SPACE = player 1, ENTER = player 2 ----
dk_enter:
    cmp numPlayers, 2
    jne dk_done             ; ENTER does nothing in single player
    mov al, 1               ; player 2
    jmp dk_act
dk_space:
    mov al, 0               ; player 1
dk_act:
    call SelectPlayer       ; make that player active
    cmp stalled, 0
    jne dk_done             ; a stalled cab can do nothing
    call TaxiAction         ; pick up or drop off
    jmp dk_done

    ; ---- pause, sound, quit ----
dk_pause:
    call PauseGame          ; waits until P or ESC
    jmp dk_done
dk_sound:
    xor soundOn, 1          ; 1 -> 0 -> 1 ... (XOR with 1 flips bit 0)
    mov si, offset msgSoundOn
    cmp soundOn, 0
    jne dk_soundMsg         ; sound is on now: "SOUND ON"
    mov si, offset msgSoundOff  ; sound is off now: "SOUND OFF"
dk_soundMsg:
    mov ah, A_MSG_INFO
    call SetMessage
    mov bx, NOTE_C6         ; a beep, heard only when the sound was switched on
    call PlayTone
    jmp dk_done
dk_quit:
    mov gameOver, END_QUIT  ; RunGame sees this and stops
dk_done:
    pop si                  ; restore in reverse order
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
;   Note    : JGE is a SIGNED jump (it understands negative numbers), so a
;             score of -3 (FFFDh) counts as "below 0". JAE would see FFFDh
;             as 65533, a big positive number.
; ------------------------------------------------------------------------------
CheckRules proc
    cmp gameOver, 0
    jne cru_done            ; already over
    cmp numPlayers, 2
    je cru_duel             ; the duel has its own rules

    ; ---- single player ----
    cmp score, 0
    jge cru_fuel            ; signed: score >= 0 is fine
    mov gameOver, END_BROKE ; score below 0: broke
    jmp cru_done
cru_fuel:
    cmp fuelLeft, 0
    jne cru_time
    mov gameOver, END_FUEL  ; empty tank
    jmp cru_done
cru_time:
    cmp gameMode, MODE_ENDLESS
    je cru_done             ; endless mode: no clock
    cmp timeLeft, 0
    jne cru_done
    mov gameOver, END_TIME  ; the clock reached 0
    jmp cru_done

    ; ---- duel: an empty tank stalls that cab, the clock decides ----
cru_duel:
    push ax                 ; save the registers we use here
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
    cmp byte ptr [si+PO_STALL], 0   ; player 2 stalled too?
    je cru_clock
    mov gameOver, END_FUEL  ; both tanks empty
    jmp cru_duelEnd
cru_clock:
    cmp timeLeft, 0
    jne cru_duelEnd
    mov gameOver, END_TIME  ; time is up: the scores decide
cru_duelEnd:
    pop si                  ; restore in reverse order
    pop ax
cru_done:
    ret
CheckRules endp

; ------------------------------------------------------------------------------
; CheckStall
;   Purpose : duel: the active cab stops for good when its tank is empty
;   Input   : none
;   Output  : none (all registers kept). stalled = 1 and a message.
;   Calls   : SetMessage, PlayTune
; ------------------------------------------------------------------------------
CheckStall proc
    push ax                 ; save the registers we use
    push si
    cmp stalled, 0
    jne cst_done            ; already stalled
    cmp fuelLeft, 0
    jne cst_done            ; still fuel in the tank
    mov stalled, 1          ; this cab cannot move any more
    mov si, offset msgStalled
    mov ah, A_MSG_BAD       ; red text
    call SetMessage
    mov si, offset tuneStall    ; the engine dies
    call PlayTune
cst_done:
    pop si                  ; restore in reverse order
    pop ax
    ret
CheckStall endp

; ------------------------------------------------------------------------------
; PauseGame
;   Purpose : stop the game until P (resume) or ESC (end the shift)
;   Input   : none
;   Output  : none (all registers kept). ESC sets gameOver = END_QUIT.
;   Calls   : PrintStr, WaitKey, PlayTune
; ------------------------------------------------------------------------------
PauseGame proc
    push ax                 ; save the registers we use
    push bx
    push cx
    push dx
    push si
    mov si, offset msgPaused    ; show "PAUSED" in the message line
    mov dh, msgRow          ; DH = row
    mov dl, LABEL_COL       ; DL = column
    mov bl, A_MSG_PAUSE     ; BL = colour
    mov cl, MSG_WIDTH       ; CL = width (the rest is filled with blanks)
    call PrintStr
    mov si, offset tunePause    ; two falling notes
    call PlayTune
pg_key:
    call WaitKey            ; here we DO wait: the game stands still
    cmp al, K_ESC
    je pg_quit
    or al, 20h              ; lower case
    cmp al, 'p'
    je pg_resume
    jmp pg_key              ; any other key: keep waiting
pg_quit:
    mov gameOver, END_QUIT  ; ESC during the pause ends the shift
    jmp pg_clock
pg_resume:
    mov si, offset tuneResume   ; two rising notes
    call PlayTune
pg_clock:
    mov ah, 2Ch             ; restart the second counter, so the time
    int 21h                 ; of the pause is not taken from the clock
    mov lastSec, dh
    mov hudDirty, 1         ; redraw the panel (removes "PAUSED")
    pop si                  ; restore in reverse order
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
    push ax                 ; save the registers we use
    push cx
    push dx
    mov ah, 86h             ; BIOS function 86h = "wait"
    mov cx, 0               ; CX:DX = 0:40000 microseconds
    mov dx, FRAME_US
    int 15h                 ; the CPU waits here
    pop dx                  ; restore in reverse order
    pop cx
    pop ax
    ret
FrameDelay endp
