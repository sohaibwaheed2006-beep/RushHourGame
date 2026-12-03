; ==============================================================================
;  data.inc  -  Variables and tables (data segment)
;  Part of RUSH HOUR - CITY TAXI  (main file: RUSHHOUR.asm)
; ==============================================================================
;
;  WHAT THIS FILE DOES
;    Declares every variable and table of the game: the city map, the
;    look-up tables used for drawing, the VGA pictures and colours, the
;    player blocks, traffic, passengers, the clock, the settings and the
;    hall of fame.
;
;  KEY IDEAS
;    * DB = define byte (1 byte), DW = define word (2 bytes).
;    * "n dup(0)" reserves n elements, all set to 0 (an array).
;    * The 20 x 20 map is a 2D grid kept in a 1D array of 400 bytes:
;          index = y * 20 + x          (row after row, "row-major order")
;    * Parallel arrays: npcX[i], npcY[i] and npcDir[i] together describe
;      traffic car number i. The same for passengers (paX, paY, paOn).
;    * Look-up tables: tileCh1[code] gives the character of a tile code
;      directly, without any CMP / jump chain.
;    * The active player is one 32-byte block (taxiX .. playerName). In a
;      saved copy the fields are reached by offset, e.g. [si+PO_X].
; ==============================================================================

; ---- the city: 0 = road, 1 = building, 4 = fuel station ----------------------
; one line = one map row (y), 20 cells from left (x = 0) to right (x = 19)
cityTemplate db 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
             db 0,1,1,1,0,0,1,1,1,1,1,1,1,1,0,0,1,1,1,0
             db 0,1,1,1,0,0,1,1,1,1,1,1,1,1,0,0,1,1,1,0
             db 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
             db 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
             db 0,1,1,1,0,0,1,1,1,0,0,0,4,0,0,0,1,1,1,0
             db 0,1,1,1,0,0,1,1,1,0,0,0,0,0,0,0,1,1,1,0
             db 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
             db 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
             db 0,1,1,1,1,1,1,1,1,0,0,1,1,1,0,0,1,1,1,0
             db 0,1,1,1,1,1,1,1,1,0,0,1,1,1,0,0,1,1,1,0
             db 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
             db 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
             db 0,0,0,0,0,0,1,1,1,0,0,1,1,1,0,0,1,1,1,0
             db 0,0,4,0,0,0,1,1,1,0,0,1,1,1,0,0,1,1,1,0
             db 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
             db 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
             db 0,1,1,1,0,0,1,1,1,0,0,1,1,1,1,1,1,1,1,0
             db 0,1,1,1,0,0,1,1,1,0,0,1,1,1,1,1,1,1,1,0
             db 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
; the map used while playing: a fresh copy of cityTemplate at the start of
; every game (ResetGame), then trees and $ are added to it
cityMap      db 400 dup(0)           ; 20 x 20 = 400 bytes, index = y * 20 + x

; which picture every road and building cell uses (picture numbers, see
; LOOK_xxx in constants.inc). Filled once at the start by BuildLooks: in plain
; text mode it is a copy of cityTemplate, on a VGA card it adds lane lines,
; roofs and front walls.
cellLook     db 400 dup(0)           ; index = y * 20 + x, like cityMap

; ---- how each tile looks: index = tile code or picture number -------------------
; a map cell is 2 characters wide on the screen: tileCh1 left, tileCh2 right.
; Entries 0..4 are the tile codes C_FREE .. C_FUEL (all that plain text mode
; uses). Entries 5..24 are only used on a VGA card (picture numbers from
; cellLook): lane lines, roofs and front walls.
;                road     building    tree      bonus    fuel
tileCh1      db  ' ',     SYM_SHADE,  SYM_TREE, '$',     'F'      ; 0..4
             db  CH_LANE_B, CH_LANE_T, ' ', CH_LANE_L               ; 5..8 lane lines
             db  CH_ROOF_L, CH_ROOF_M, CH_ROOF_AC, CH_ROOF_M        ; 9..12 roofs, brick set
             db  CH_ROOF_L, CH_ROOF_M, CH_ROOF_AC, CH_ROOF_M        ; 13..16 roofs, sand set
             db  CH_WALL_L, CH_WALL_M, CH_WALL_M, CH_WALL_M         ; 17..20 walls, brick
             db  CH_WALL_L, CH_WALL_M, CH_WALL_M, CH_WALL_M         ; 21..24 walls, sand
tileCh2      db  ' ',     SYM_SHADE,  ' ',      ' ',     ' '      ; right character
             db  ' ', ' ', CH_LANE_R, ' '
             db  CH_ROOF_M, CH_ROOF_M, CH_ROOF_AC+1, CH_ROOF_R
             db  CH_ROOF_M, CH_ROOF_M, CH_ROOF_AC+1, CH_ROOF_R
             db  CH_WALL_M, CH_WALL_M, CH_WALL_DOOR, CH_WALL_R
             db  CH_WALL_M, CH_WALL_M, CH_WALL_DOOR, CH_WALL_R
tileAttr     db  A_ROAD,  A_BUILDING, A_TREE,   A_BONUS, A_FUEL   ; colour
             db  A_LANE, A_LANE, A_LANE, A_LANE
             db  A_ROOF, A_ROOF, A_ROOF, A_ROOF
             db  A_ROOF, A_ROOF, A_ROOF, A_ROOF
             db  A_WALL_BRICK, A_WALL_BRICK, A_WALL_BRICK, A_WALL_BRICK
             db  A_WALL_SAND,  A_WALL_SAND,  A_WALL_SAND,  A_WALL_SAND
; entries 0..4 on a VGA card: LoadGameFont copies them over the 3 tables
;                road     building      tree        bonus       fuel
vgaTileCh1   db  ' ',     CH_WALL_M,    CH_TREE,    CH_COIN,    CH_PUMP
vgaTileCh2   db  ' ',     CH_WALL_M,    CH_TREE+1,  CH_COIN+1,  CH_PUMP+1
vgaTileAttr  db  A_ROAD,  A_WALL_BRICK, A_TREE,     A_BONUS,    A_PUMP

; ---- one step in each direction: x + dirDX[dir], y + dirDY[dir] ---------------
;                up    right  down  left
dirDX        db  0,    1,     0,    0FFh        ; 0FFh = -1 (two's complement)
dirDY        db  0FFh, 0,     1,    0           ; y grows downwards on the screen

; ---- characters of the things that move or blink (2 per map cell) -------------
; cabs and cars: index = direction. Plain text mode (emu8086): the cab is a
; checker band + an arrow, a car two small squares, a passenger a smiley and
; a target "> <". With a VGA card LoadGameFont copies vgaChars over this
; block (VGA_CHARS = 20 bytes, keep the order), so they become pictures.
;                up            right            down            left
taxiCh1      db  SYM_SHADE,    SYM_SHADE,       SYM_SHADE,      SYM_ARROW_LEFT  ; cab, left half
taxiCh2      db  SYM_ARROW_UP, SYM_ARROW_RIGHT, SYM_ARROW_DOWN, SYM_SHADE       ; cab, right half
carCh1       db  SYM_CAR,      SYM_CAR,         SYM_CAR,        SYM_CAR         ; car, left half
carCh2       db  SYM_CAR,      SYM_CAR,         SYM_CAR,        SYM_CAR         ; car, right half
personCh1    db  SYM_PERSON                  ; waiting passenger, left half
personCh2    db  ' '                         ;   right half
targetCh1    db  SYM_TARGET1                 ; drop-off target, left half
targetCh2    db  SYM_TARGET2                 ;   right half
; the same block with the VGA pictures (characters from gameFont)
;                up            right            down            left
vgaChars     db  CH_CAB,       CH_CAB+2,        CH_CAB+4,       CH_CAB+6        ; cab, left half
             db  CH_CAB+1,     CH_CAB+3,        CH_CAB+5,       CH_CAB+7        ; cab, right half
             db  CH_CAR,       CH_CAR+2,        CH_CAR+4,       CH_CAR+6        ; car, left half
             db  CH_CAR+1,     CH_CAR+3,        CH_CAR+5,       CH_CAR+7        ; car, right half
             db  CH_PERSON, CH_PERSON+1, CH_TARGET, CH_TARGET+1  ; passenger, target
cabAttr1     db  A_TAXI_YELLOW               ; colour of the yellow cab
cabAttr2     db  A_TAXI_RED                  ; colour of the red cab
blinkOn      db  0                           ; targets blink: 0 / 1, changes every half second
vgaOn        db  0                           ; 1 = VGA card found: our pictures and colours are used

; ---- VGA pictures: characters 80h..A6h, 8 x 16 pixels each ----------------------
; one byte = one line of 8 pixels, bit 7 = the left pixel (1 = text colour,
; 0 = background colour). Most pictures are 2 characters wide (16 x 16).
; Cabs and cars: side view when driving left / right, back view when driving
; up, front view when driving down; the cab has a roof sign and a checker band.
gameFont     db  00h,03h,01h,0Fh,1Fh,20h,7Fh,7Fh,6Fh,7Fh,55h,2Ah,70h,70h,00h,00h  ; 80h cab up, left half
             db  00h,0C0h,80h,0F0h,0F8h,04h,0FEh,0FEh,0F6h,0FEh,54h,0AAh,0Eh,0Eh,00h,00h  ; 81h cab up, right half
             db  00h,03h,01h,07h,09h,11h,21h,7Fh,0FFh,0AAh,55h,0E7h,24h,3Ch,18h,00h  ; 82h cab right, left half
             db  00h,0C0h,80h,0E0h,10h,08h,04h,0FEh,0FFh,0AAh,55h,0E7h,24h,3Ch,18h,00h  ; 83h cab right, right half
             db  00h,03h,01h,0Fh,10h,20h,7Fh,7Fh,4Fh,7Fh,55h,2Ah,70h,70h,00h,00h  ; 84h cab down, left half
             db  00h,0C0h,80h,0F0h,08h,04h,0FEh,0FEh,0F2h,0FEh,54h,0AAh,0Eh,0Eh,00h,00h  ; 85h cab down, right half
             db  00h,03h,01h,07h,08h,10h,20h,7Fh,0FFh,55h,0AAh,0E7h,24h,3Ch,18h,00h  ; 86h cab left, left half
             db  00h,0C0h,80h,0E0h,90h,88h,84h,0FEh,0FFh,55h,0AAh,0E7h,24h,3Ch,18h,00h  ; 87h cab left, right half
             db  00h,00h,00h,0Fh,1Fh,20h,7Fh,7Fh,6Fh,7Fh,4Fh,7Fh,70h,70h,00h,00h  ; 88h car up, left half
             db  00h,00h,00h,0F0h,0F8h,04h,0FEh,0FEh,0F6h,0FEh,0F2h,0FEh,0Eh,0Eh,00h,00h  ; 89h car up, right half
             db  00h,00h,00h,07h,09h,11h,21h,7Fh,0FFh,0FFh,0FFh,0E7h,24h,3Ch,18h,00h  ; 8Ah car right, left half
             db  00h,00h,00h,0E0h,10h,08h,04h,0FEh,0FFh,0FFh,0FFh,0E7h,24h,3Ch,18h,00h  ; 8Bh car right, right half
             db  00h,00h,00h,0Fh,10h,20h,7Fh,7Fh,4Fh,7Fh,6Fh,7Fh,70h,70h,00h,00h  ; 8Ch car down, left half
             db  00h,00h,00h,0F0h,08h,04h,0FEh,0FEh,0F2h,0FEh,0F6h,0FEh,0Eh,0Eh,00h,00h  ; 8Dh car down, right half
             db  00h,00h,00h,07h,08h,10h,20h,7Fh,0FFh,0FFh,0FFh,0E7h,24h,3Ch,18h,00h  ; 8Eh car left, left half
             db  00h,00h,00h,0E0h,90h,88h,84h,0FEh,0FFh,0FFh,0FFh,0E7h,24h,3Ch,18h,00h  ; 8Fh car left, right half
             db  07h,1Fh,3Eh,7Fh,7Bh,7Fh,3Fh,6Fh,7Ah,2Ah,15h,05h,01h,01h,06h,00h  ; 90h tree, left half
             db  60h,0F0h,0F8h,0FCh,0FAh,0FEh,0BCh,0FCh,0AEh,0A8h,50h,40h,80h,80h,60h,00h  ; 91h tree, right half
             db  00h,07h,1Fh,3Fh,7Ch,79h,79h,7Ch,7Fh,7Fh,7Eh,7Ch,3Fh,1Fh,07h,00h  ; 92h coin, left half
             db  00h,0E0h,0F8h,7Ch,3Eh,7Eh,7Eh,3Eh,3Eh,5Eh,5Eh,3Eh,7Ch,0F8h,0E0h,00h  ; 93h coin, right half
             db  00h,1Fh,3Fh,30h,30h,30h,3Fh,3Fh,30h,37h,30h,3Fh,3Fh,7Fh,7Fh,00h  ; 94h fuel pump, left half
             db  00h,0C0h,0E0h,6Ch,62h,62h,0E2h,0E2h,67h,67h,62h,0E0h,0E0h,0F0h,0F0h,00h  ; 95h fuel pump, right half
             db  00h,00h,03h,07h,07h,03h,07h,0Fh,0Bh,0Bh,0Bh,03h,03h,03h,07h,00h  ; 96h passenger, left half
             db  00h,10h,90h,0D0h,0D0h,0B0h,0E0h,0E0h,0E0h,0E0h,0E0h,0E0h,60h,60h,70h,00h  ; 97h passenger, right half
             db  0E0h,80h,80h,03h,07h,0Eh,0Ch,0Eh,07h,03h,01h,00h,00h,80h,80h,0E0h  ; 98h target, left half
             db  07h,01h,01h,0C0h,0E0h,70h,30h,70h,0E0h,0C0h,80h,00h,00h,01h,01h,07h  ; 99h target, right half
             db  00h,00h,00h,00h,00h,00h,00h,00h,00h,00h,00h,00h,00h,00h,00h,0FFh  ; 9Ah lane line at the bottom
             db  0FFh,00h,00h,00h,00h,00h,00h,00h,00h,00h,00h,00h,00h,00h,00h,00h  ; 9Bh lane line at the top
             db  00h,00h,00h,00h,01h,01h,01h,01h,01h,01h,01h,01h,00h,00h,00h,00h  ; 9Ch lane line on the right
             db  00h,00h,00h,00h,80h,80h,80h,80h,80h,80h,80h,80h,00h,00h,00h,00h  ; 9Dh lane line on the left
             db  0FFh,80h,0BFh,0A0h,0A0h,0A0h,0A0h,0A0h,0A0h,0A0h,0A0h,0A0h,0BFh,80h,0FFh,0FFh  ; 9Eh roof, left edge
             db  0FFh,00h,0FFh,00h,00h,00h,00h,00h,00h,00h,00h,00h,0FFh,00h,0FFh,0FFh  ; 9Fh roof, middle
             db  0FFh,01h,0FDh,05h,05h,05h,05h,05h,05h,05h,05h,05h,0FDh,01h,0FFh,0FFh  ; A0h roof, right edge
             db  0FFh,00h,0FFh,00h,00h,1Fh,10h,17h,14h,17h,10h,1Fh,0FFh,00h,0FFh,0FFh  ; A1h air conditioner, left half
             db  0FFh,00h,0FFh,00h,00h,0E0h,20h,0A0h,0A0h,0A0h,20h,0E0h,0FFh,00h,0FFh,0FFh  ; A2h air conditioner, right half
             db  80h,80h,0BCh,0BCh,0BCh,0BCh,80h,80h,80h,0BCh,0BCh,0BCh,0BCh,80h,80h,0FFh  ; A3h wall, left edge
             db  00h,00h,3Ch,3Ch,3Ch,3Ch,00h,00h,00h,3Ch,3Ch,3Ch,3Ch,00h,00h,0FFh  ; A4h wall, middle
             db  01h,01h,3Dh,3Dh,3Dh,3Dh,01h,01h,01h,3Dh,3Dh,3Dh,3Dh,01h,01h,0FFh  ; A5h wall, right edge
             db  00h,00h,3Ch,3Ch,3Ch,3Ch,00h,00h,7Eh,3Ch,3Ch,34h,3Ch,3Ch,3Ch,0FFh  ; A6h wall with a door

; ---- VGA colours (LoadGameFont) -------------------------------------------------
; palette register i -> colour register i, for i = 0..15, then the border colour
palRegs      db  0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 0
; the 16 colours: red, green, blue, each 0..63
gamePalette  db   0,  0,  0             ; 0 black
             db   7, 14, 30             ; 1 dark blue
             db   8, 37, 18             ; 2 green
             db   7, 40, 45             ; 3 cyan
             db  44,  9,  7             ; 4 red
             db  39, 22, 16             ; 5 brick
             db  50, 43, 31             ; 6 sand
             db  46, 47, 49             ; 7 light grey
             db  17, 18, 20             ; 8 asphalt
             db  19, 33, 61             ; 9 blue
             db  27, 48, 18             ; A leaf green
             db  31, 56, 61             ; B light cyan
             db  60, 20, 15             ; C light red
             db  48, 22, 53             ; D violet
             db  63, 52, 15             ; E taxi yellow
             db  61, 61, 62             ; F white

; ---- colours of the 8 traffic cars (on the grey road) ---------------------------
;                blue  pink  white  red   (and the same again; pink is violet on VGA)
npcColor     db  89h, 8Dh, 8Fh, 8Ch, 89h, 8Dh, 8Fh, 8Ch  ; car i has colour npcColor[i]

; ---- difficulty tables: index = difficulty (0 = easy, 1 = medium, 2 = hard) -----
diffTrees    db  6, 9, 12            ; trees in the city
diffCars     db  3, 5, 7             ; traffic cars at the start
diffDelay    db  8, 6, 4             ; frames between two traffic moves
diffTime     dw  120, 90, 60         ; seconds on the clock in career mode (words!)

; ---- the ACTIVE player ----------------------------------------------------------
; Everything about one cab lives in this 32-byte block. In a two-player duel
; the player who is acting right now sits here and the other one waits in
; p1Save / p2Save (see SelectPlayer in players.inc).
; Keep this order: the PO_xxx offsets in constants.inc depend on it.
;                                    offset  meaning
taxiX        db  0                   ; +0   column of the cab (0..19)
taxiY        db  0                   ; +1   row of the cab (0..19)
taxiDir      db  DIR_RIGHT           ; +2   0 up, 1 right, 2 down, 3 left
taxiType     db  CAB_YELLOW          ; +3   1 = yellow cab, 2 = red cab
taxiAttr     db  A_TAXI_YELLOW       ; +4   colour of the cab
destAttr     db  A_DEST              ; +5   colour of this player's target
fuelLeft     db  FUEL_MAX            ; +6   fuel in the tank (0..100)
carrying     db  0                   ; +7   1 = a passenger is in the cab
dstX         db  0                   ; +8   target cell of that passenger
dstY         db  0                   ; +9
crashCool    db  0                   ; +10  frames in which crashes do not count
stalled      db  0                   ; +11  1 = out of fuel (duel)
pickupSec    dw  0                   ; +12  game second of the pick-up (for the tip)
score        dw  0                   ; +14  points (signed, can go below 0)
trips        dw  0                   ; +16  passengers delivered
crashes      dw  0                   ; +18  crashes so far
playerName   db  12 dup(0)           ; +20  name, 0-terminated (NAME_LEN bytes)
; ---- the two save slots and who is active ----
p1Save       db  32 dup(0)           ; player 1 waits here while player 2 is active
p2Save       db  32 dup(0)           ; player 2 waits here while player 1 is active
curPlayer    db  0                   ; 0 or 1: whose block is the active one
numPlayers   db  1                   ; 1 = single player, 2 = duel
name2        db  12 dup(0)           ; player 2's name between games
totalTrips   dw  0                   ; drop-offs of both players (for the levels)
winBuf       db  24 dup(0)           ; text "<name> WINS!" is built here

; ---- traffic: car i = npcX[i], npcY[i], npcDir[i] -------------------------------
npcCount     db  0                   ; cars in the city right now
npcX         db  8 dup(0)            ; NPC_MAX cars
npcY         db  8 dup(0)            ; row of car i
npcDir       db  8 dup(0)            ; direction of car i (DIR_xxx)
npcDelay     db  6                   ; frames between two traffic moves
frameCount   db  0                   ; frames since the last traffic move

; ---- passengers: passenger i = paX[i], paY[i], paOn[i] --------------------------
paX          db  3 dup(0)            ; PASS_MAX passengers
paY          db  3 dup(0)            ; row of passenger i
paOn         db  3 dup(0)            ; 1 = this passenger is waiting

; ---- clock and level ------------------------------------------------------------
gameLevel    db  1                   ; level 1, 2, 3 ...
timeLeft     dw  0                   ; seconds left on the clock
gameSecs     dw  0                   ; seconds played in this game
lastSec      db  0FFh                ; the real-time second seen last (DOS clock)

; ---- settings and flow ----------------------------------------------------------
gameMode     db  MODE_CAREER         ; MODE_xxx
difficulty   db  0                   ; 0 easy, 1 medium, 2 hard
gameOver     db  0                   ; END_xxx code, 0 = still playing
soundOn      db  1                   ; 1 = sound on (key M switches it)
boardDirty   db  0                   ; 1 = redraw the whole city this frame
hudDirty     db  0                   ; 1 = redraw the side panel values this frame
spawnNoEdge  db  0                   ; 1 = FindFreeCell avoids the edge roads (for trees)

; ---- sound effects: played by PlayTune (utils.inc) ----------------------------------
; one note = dw divisor, milliseconds   (divisor REST = silence)
; the end   = dw 0, 0
tuneStart    dw  NOTE_C5, 150, REST, 100, NOTE_C5, 150, REST, 100   ; "ready ..."
             dw  NOTE_C6, 300, 0, 0                                  ; "... GO!"
tuneClick    dw  NOTE_C6, 25, 0, 0                                   ; menu choice
tunePick     dw  NOTE_G5, 50, NOTE_C6, 80, 0, 0                      ; passenger gets in
tuneDrop     dw  NOTE_C5, 60, NOTE_E5, 60, NOTE_G5, 100, 0, 0        ; passenger dropped off
tuneTip      dw  NOTE_C5, 50, NOTE_E5, 50, NOTE_G5, 50, NOTE_C6, 50  ; drop-off with a tip
             dw  NOTE_E6, 140, 0, 0
tuneBonus    dw  NOTE_B5, 40, NOTE_E6, 130, 0, 0                     ; $ cash: a coin
tuneFuel     dw  NOTE_C5, 35, NOTE_D5, 35, NOTE_E5, 35, NOTE_F5, 35  ; tank filling up
             dw  NOTE_G5, 35, NOTE_A5, 35, NOTE_B5, 35, NOTE_C6, 90, 0, 0
tuneLowFuel  dw  NOTE_A4, 120, REST, 60, NOTE_A4, 120, 0, 0          ; fuel warning
tuneStall    dw  NOTE_C4, 150, NOTE_A3, 150, NOTE_F3, 300, 0, 0      ; duel: engine dies
tuneError    dw  NOTE_E4, 60, NOTE_C4, 100, 0, 0                     ; nobody here / wrong place
tuneCrash    dw  NOTE_BUZZ, 80, NOTE_C3, 120, 0, 0                   ; crash
tuneLevel    dw  NOTE_C5, 70, NOTE_E5, 70, NOTE_G5, 70, NOTE_C6, 70  ; level up
             dw  NOTE_G5, 70, NOTE_C6, 200, 0, 0
tunePause    dw  NOTE_C6, 60, NOTE_G5, 90, 0, 0                      ; pause (down)
tuneResume   dw  NOTE_G5, 60, NOTE_C6, 90, 0, 0                      ; resume (up)
tuneGameOver dw  NOTE_C5, 180, NOTE_G4, 180, NOTE_E4, 180            ; game over
             dw  NOTE_C4, 400, 0, 0
tuneRecord   dw  NOTE_C5, 100, NOTE_E5, 100, NOTE_G5, 100, NOTE_C6, 200 ; new #1 score
             dw  NOTE_G5, 100, NOTE_C6, 400, 0, 0
tuneRanked   dw  NOTE_G5, 80, NOTE_C6, 80, NOTE_E6, 160, 0, 0        ; into the hall of fame
tuneWin      dw  NOTE_C6, 100, NOTE_G5, 100, NOTE_C6, 100, NOTE_E6, 100 ; duel result
             dw  NOTE_G6, 300, 0, 0

; ---- message in the side panel ----------------------------------------------------
msgPtr       dw  0                   ; address of the text
msgAttr      db  0                   ; its colour
msgTime      db  0                   ; seconds left to show it
msgOwner     db  0                   ; player the message is about (duel)
msgRow       db  ROW_MSG             ; screen row of the message line

; ---- our interrupt 60h (vectors.inc) ------------------------------------------------
oldIntOfs    dw  0                   ; the vector that was in the table before us,
oldIntSeg    dw  0                   ; written back when the game exits
intReady     db  0                   ; 1 = PutChar goes through INT 60h

; ---- helper variables ----------------------------------------------------------------
seed         dw  1234h               ; random number generator state
numBuf       db  8 dup(0)            ; PrintNum builds the digits here
numPos       dw  0                   ; PrintNum keeps DX, BL, CL here
numAttr      db  0                   ; colour
numWidth     db  0                   ; field width
frRow        db  0                   ; DrawFrame keeps its corner and size here
frCol        db  0                   ; corner column
frH          db  0                   ; inner height
frW          db  0                   ; inner width

; ---- hall of fame: saved to disk as ONE block, keep these three together --------
lbCount      db  0                   ; entries used (0..10)
lbNames      db  120 dup(0)          ; 10 names x 12 bytes, best first
lbScores     dw  10 dup(0)           ; 10 scores, sorted high -> low
newRank      db  0                   ; rank of the last recorded score (0 = none)
scoreFile    db  "RHSCORES.DAT", 0   ; file name, 0-terminated (DOS needs that)
