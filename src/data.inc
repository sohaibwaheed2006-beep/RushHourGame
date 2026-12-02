; ==============================================================================
;  data.inc  -  Variables and tables (data segment)
;  Part of RUSH HOUR - CITY TAXI  (main file: RUSHHOUR.asm)
; ==============================================================================
;
;  WHAT THIS FILE DOES
;    Declares every variable and table of the game: the city map, the
;    look-up tables used for drawing, the taxi font, the player blocks,
;    traffic, passengers, the clock, the settings and the hall of fame.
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

; ---- how each tile looks: index = tile code C_FREE .. C_FUEL ------------------
; a map cell is 2 characters wide on the screen: tileCh1 left, tileCh2 right
;                road     building    tree      bonus    fuel
tileCh1      db  ' ',     SYM_SHADE,  SYM_TREE, '$',     'F'  ; left character
tileCh2      db  ' ',     SYM_SHADE,  ' ',      ' ',     ' '  ; right character
tileAttr     db  A_ROAD,  A_BUILDING, A_TREE,   A_BONUS, A_FUEL  ; colour

; ---- one step in each direction: x + dirDX[dir], y + dirDY[dir] ---------------
;                up    right  down  left
dirDX        db  0,    1,     0,    0FFh        ; 0FFh = -1 (two's complement)
dirDY        db  0FFh, 0,     1,    0           ; y grows downwards on the screen

; ---- taxi picture for each direction (2 characters) ----------------------------
; Without a VGA card (emu8086): a checker band and an arrow, e.g. right = band + arrow.
; With a VGA card (DOSBox, browser) LoadTaxiFont copies fontCh1/fontCh2 over
; these two tables, so the cab becomes a real taxi picture.
;                up            right            down            left
taxiCh1      db  SYM_SHADE,    SYM_SHADE,       SYM_SHADE,      SYM_ARROW_LEFT  ; left half
taxiCh2      db  SYM_ARROW_UP, SYM_ARROW_RIGHT, SYM_ARROW_DOWN, SYM_SHADE  ; right half
fontCh1      db  0D0h, 0D2h,  0D4h, 0D6h     ; the same with the VGA taxi font
fontCh2      db  0D1h, 0D3h,  0D5h, 0D7h  ; (right halves)
cabAttr1     db  A_TAXI_YELLOW               ; colour of the yellow cab
cabAttr2     db  A_TAXI_RED                  ; colour of the red cab
blinkOn      db  0                           ; targets blink: 0 / 1, changes every half second

; ---- VGA taxi pictures: characters D0h..D7h, 8 x 16 pixels each ----------------
; one byte = one line of 8 pixels (bit = 1 means the pixel is on).
; every picture is 2 characters wide (16 x 16): side view with a roof sign,
; checker stripe and wheels for left / right, front and back view for down / up
taxiFont     db  00h,03h,03h,1Fh,20h,20h,7Fh,0FFh,0BFh,0BFh,0FFh,0F8h,0FFh,70h,70h,00h  ; D0 up, left half
             db  00h,0C0h,0C0h,0F8h,04h,04h,0FEh,0FFh,0FDh,0FDh,0FFh,1Fh,0FFh,0Eh,0Eh,00h  ; D1 up, right half
             db  00h,00h,07h,07h,1Fh,24h,64h,0FFh,0FFh,0AAh,0D5h,0FFh,0FFh,3Ch,24h,18h  ; D2 right, left half
             db  00h,00h,80h,80h,0F0h,90h,98h,0FEh,0FEh,0ABh,55h,0FFh,0FFh,3Ch,24h,18h  ; D3 right, right half
             db  00h,03h,03h,1Fh,20h,20h,7Fh,0FFh,9Fh,9Fh,0FFh,0D5h,0FFh,70h,70h,00h  ; D4 down, left half
             db  00h,0C0h,0C0h,0F8h,04h,04h,0FEh,0FFh,0F9h,0F9h,0FFh,0ABh,0FFh,0Eh,0Eh,00h  ; D5 down, right half
             db  00h,00h,01h,01h,0Fh,09h,19h,7Fh,7Fh,0D5h,0AAh,0FFh,0FFh,3Ch,24h,18h  ; D6 left, left half
             db  00h,00h,0E0h,0E0h,0F8h,24h,26h,0FFh,0FFh,55h,0ABh,0FFh,0FFh,3Ch,24h,18h  ; D7 left, right half

; ---- colours of the 8 traffic cars (on the grey road) ---------------------------
;                blue  pink  white  red   (and the same again)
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
