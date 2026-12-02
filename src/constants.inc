; ==============================================================================
;  constants.inc  -  Names for numbers (EQU)
;  Part of RUSH HOUR - CITY TAXI  (main file: RUSHHOUR.asm)
; ==============================================================================
;
;  WHAT THIS FILE DOES
;    Gives every important number a name, so the code says FUEL_MAX instead
;    of 100. Change a value here (for example FUEL_MAX or START_SCORE) and
;    the whole game follows.
;
;  KEY IDEAS
;    * EQU makes a constant, not a variable: it uses no memory and has no
;      address. The assembler simply puts the value where the name is used.
;    * A number ending in h is hexadecimal. A hex number that starts with a
;      letter needs a 0 in front (0B800h), otherwise it would look like a name.
;    * A colour byte has two halves:  high 4 bits = background colour,
;                                     low 4 bits  = text colour.
;      Example: 1Fh = background 1 (blue) + text F (bright white).
;      Colour numbers: 0 black      1 blue        2 green        3 cyan
;                      4 red        5 magenta     6 brown        7 light grey
;                      8 dark grey  9 light blue  A light green  B light cyan
;                      C light red  D pink        E yellow       F white
;      (Background colours 8..F only work because InitScreen turns blinking off.)
;
;  GROUPS IN THIS FILE (in this order)
;    video + interrupt, city grid, screen layout, cell codes, directions,
;    cabs, limits, scoring and rules, game modes, player block, game over
;    reasons, keyboard, timing, sound, characters, colours
; ==============================================================================

; ---- video memory and our own interrupt (see vectors.inc) --------------------
VIDEO_SEG       equ 0B800h          ; segment of the colour text screen
GAME_INT        equ 60h             ; our interrupt number (60h..66h are free for user programs)
IVT_SEG         equ 0000h           ; the interrupt vector table starts at 0000:0000
GAME_VEC        equ 0180h           ; its entry for 60h: 60h * 4 = 180h
LAST_CELL       equ 0F9Eh           ; video offset of row 24, col 79: (24*80+79)*2

; ---- city grid ----------------------------------------------------------------
MAP_W           equ 20              ; cells in one map row    (x = 0..19)
MAP_H           equ 20              ; rows in the map         (y = 0..19)
MAP_SIZE        equ 400             ; MAP_W * MAP_H = bytes in the map

; ---- screen layout of the game screen -------------------------------------------
BOARD_ROW       equ 2               ; screen row of map row 0
BOARD_COL       equ 2               ; screen column of map column 0 (a cell is 2 columns wide)
PANEL_LEFT      equ 45              ; left border of the side panel
PANEL_W         equ 32              ; inner width of the side panel
LABEL_COL       equ 47              ; column of the labels, e.g. "Score  :"
VAL_COL         equ 56              ; column of the values next to the labels
LEGEND_COL2     equ 62              ; second column of the legend
; side panel rows in single player
ROW_DRIVER      equ 2
ROW_TAXI        equ 3
ROW_MODE        equ 4
ROW_LEVEL       equ 5
ROW_SCORE       equ 7
ROW_TIME        equ 8
ROW_TRIPS       equ 9
ROW_FUEL        equ 10
ROW_STATUS      equ 12              ; "Pick up a passenger" / "Drop off at ..."
ROW_COMPASS     equ 13              ; "Target :  12 E   3 S"
ROW_MSG         equ 15              ; the message line
ROW_LEGEND      equ 17
MSG_WIDTH       equ 30              ; characters in the message line
; side panel rows in a two-player duel
R2_MODE         equ 2
R2_TIME         equ 3
R2_LEVEL        equ 4
R2_P1           equ 6               ; player 1 header, its values on the 4 rows below
R2_P2           equ 12              ; player 2 header, its values on the 4 rows below
R2_MSG          equ 18
R2_KEYS         equ 20

; ---- what can be in a map cell ----------------------------------------------------
; codes 0..4 are stored in the map itself (cityMap),
; codes 5..7 are things that move. IsOccupied (world.inc) returns one of them.
C_FREE          equ 0               ; empty road
C_WALL          equ 1               ; building (or outside the city)
C_TREE          equ 2               ; tree              -> crash
C_BONUS         equ 3               ; $ bonus cash      -> +10
C_FUEL          equ 4               ; F fuel station    -> full tank
C_CAR           equ 5               ; traffic car, or the other cab in a duel -> crash
C_PERSON        equ 6               ; waiting passenger -> crash if you drive into one
C_TAXI          equ 7               ; the active cab itself

; ---- directions (index into dirDX, dirDY and the taxi picture tables) ------------
DIR_UP          equ 0
DIR_RIGHT       equ 1
DIR_DOWN        equ 2
DIR_LEFT        equ 3

; ---- the two cabs (values of taxiType) -----------------------------------------------
CAB_YELLOW      equ 1               ; "flashy" : tree -4, car -2
CAB_RED         equ 2               ; "sturdy" : tree -2, car -3

; ---- limits ------------------------------------------------------------------------
NPC_MAX         equ 8               ; most traffic cars at the same time
PASS_MAX        equ 3               ; passengers waiting at the same time
BONUS_COUNT     equ 4               ; $ cells in the city
FUEL_MAX        equ 100             ; a full tank (one unit per move)
LOW_FUEL        equ 20              ; warn when the tank is down to this
LOW_TIME        equ 10              ; show the clock in red from this many seconds
DIFF_COUNT      equ 3               ; difficulties: 0 = easy, 1 = medium, 2 = hard
LB_MAX          equ 10              ; entries in the hall of fame
NAME_LEN        equ 12              ; bytes per stored name (10 letters + 0 + spare)
NAME_CHARS      equ 10              ; letters a name may have
LB_BYTES        equ 141             ; hall of fame on disk: 1 (count) + 10 * 12 (names) + 10 * 2 (scores)

; ---- scoring and rules -----------------------------------------------------------
START_SCORE     equ 20              ; fare money every shift starts with
CRASH_COOLDOWN  equ 15              ; frames (~0.6 s) before another crash counts
PTS_DROP        equ 10              ; passenger delivered
PTS_TIP         equ 5               ; extra for a fast delivery
PTS_BONUS       equ 10              ; $ bonus cash collected
PEN_PERSON      equ 5               ; pedestrian hit (any cab)
PEN_TREE_YELLOW equ 4               ; tree hit with the yellow cab
PEN_TREE_RED    equ 2               ; tree hit with the red cab
PEN_CAR_YELLOW  equ 2               ; car hit with the yellow cab
PEN_CAR_RED     equ 3               ; car hit with the red cab
TIP_SECONDS     equ 20              ; deliver within this many seconds to get the tip
TRIPS_PER_LEVEL equ 3               ; drop-offs per level
TA_START_TIME   equ 40              ; time attack: seconds on the clock at the start
TA_DROP_TIME    equ 8               ; time attack: seconds added per drop-off
LVL_TIME_BONUS  equ 15              ; career: seconds added per level-up
MIN_TRIP_DIST   equ 10              ; a target should be at least 10 steps away ...
DEST_TRIES      equ 40              ; ... but after 40 random tries any free cell will do
SAFE_DIST       equ 3               ; new things appear at least 3 steps away from a cab
MSG_SECONDS     equ 3               ; how long a message stays in the side panel
NPC_DELAY_MIN   equ 2               ; fastest traffic: one move every 2 frames
TURN_CHANCE     equ 6               ; a traffic car turns by itself 1 time in 6
KEYS_PER_FRAME  equ 4               ; keys handled per frame, so both players get a turn

; ---- game modes ----------------------------------------------------------------
MODE_CAREER     equ 0
MODE_TIME       equ 1
MODE_ENDLESS    equ 2
MODE_DUEL       equ 3               ; two players on one keyboard

; ---- player state block (see "the ACTIVE player" in data.inc) --------------------
; offsets of the fields inside a 32-byte player block, used as [si+PO_X] ...
; (only the fields the code reads from a saved block have a name here)
PL_SIZE         equ 32              ; bytes in one player block
PO_X            equ 0               ; taxiX
PO_Y            equ 1               ; taxiY
PO_DIR          equ 2               ; taxiDir
PO_ATTR         equ 4               ; taxiAttr
PO_DATTR        equ 5               ; destAttr
PO_CARRY        equ 7               ; carrying
PO_DSTX         equ 8               ; dstX
PO_DSTY         equ 9               ; dstY
PO_STALL        equ 11              ; stalled
PO_SCORE        equ 14              ; score  (word)
PO_NAME         equ 20              ; playerName

; ---- why a shift ended (value of gameOver, 0 = still playing) ------------------------
END_TIME        equ 1               ; the clock reached 0
END_CRASH       equ 2               ; a crash in endless mode
END_BROKE       equ 3               ; score below 0
END_FUEL        equ 4               ; tank empty (duel: both tanks empty)
END_QUIT        equ 5               ; the player pressed ESC

; ---- keyboard ----------------------------------------------------------------------
SC_UP           equ 48h             ; scan codes of the arrow keys
SC_DOWN         equ 50h             ; (arrow keys have no ASCII code, AL = 0)
SC_LEFT         equ 4Bh
SC_RIGHT        equ 4Dh
K_ESC           equ 27              ; ASCII codes
K_ENTER         equ 13
K_BKSP          equ 8
K_SPACE         equ 32

; ---- timing (microseconds, for INT 15h / AH = 86h) ---------------------------------
FRAME_US        equ 40000           ; 40 ms between frames
TONE_US         equ 50000           ; 50 ms per beep

; ---- sound: PIT divisor = 1193180 / frequency (bigger number = lower tone) ----------
TONE_CRASH      equ 6000            ; about 200 Hz, low
TONE_PICK       equ 1500            ; about 800 Hz
TONE_DROP       equ 1000            ; about 1200 Hz
TONE_BONUS      equ 700             ; about 1700 Hz
TONE_LEVEL      equ 500             ; about 2400 Hz, high

; ---- characters used for drawing (IBM PC character set, code page 437) ------------
SYM_PERSON      equ 02h             ; smiley face  = a waiting passenger
SYM_TREE        equ 05h             ; club         = a tree
SYM_CAR         equ 0FEh            ; small square = a traffic car (2 of them per cell)
SYM_TARGET1     equ 10h             ; right arrow  \  together they look like  > <
SYM_TARGET2     equ 11h             ; left arrow   /  = the drop-off target
SYM_SHADE       equ 0B1h            ; medium shade = buildings, and the cab's checker band
SYM_GAUGE_FULL  equ 0DBh            ; full block   = filled part of the fuel gauge
SYM_GAUGE_EMPTY equ 0B0h            ; light shade  = empty part of the fuel gauge
SYM_ARROW_UP    equ 1Eh             ; the arrow on the text-mode cab, one per direction
SYM_ARROW_RIGHT equ 10h
SYM_ARROW_DOWN  equ 1Fh
SYM_ARROW_LEFT  equ 11h
BOX_TL          equ 0C9h            ; double-line box (DrawFrame): top-left corner
BOX_TR          equ 0BBh            ;   top-right corner
BOX_BL          equ 0C8h            ;   bottom-left corner
BOX_BR          equ 0BCh            ;   bottom-right corner
BOX_HORIZ       equ 0CDh            ;   horizontal edge
BOX_VERT        equ 0BAh            ;   vertical edge
SEP_LEFT        equ 0C7h            ; panel separator (PanelSeparator): joint on the left border
SEP_RIGHT       equ 0B6h            ;   joint on the right border
SEP_LINE        equ 0C4h            ;   thin horizontal line

; ---- colours (background * 16 + text colour, see the table at the top) -----------
A_SCREEN        equ 07h             ; light grey on black: normal screen
A_TITLEBAR      equ 1Fh             ; white on blue
A_FOOTER        equ 70h             ; black on light grey
A_FRAME         equ 03h             ; cyan on black: box lines
A_DIM           equ 08h             ; dark grey on black: hints
A_LABEL         equ 07h             ; light grey: labels
A_VALUE         equ 0Fh             ; white: values
A_HEAD          equ 0Eh             ; yellow: headings
A_KEY           equ 0Bh             ; light cyan
A_WARN          equ 0Ch             ; light red: warnings
A_GOOD          equ 0Ah             ; light green: good news
A_HILITE        equ 0E0h            ; black on yellow: the chosen menu line
A_INPUT         equ 1Fh             ; white on blue: name input field
A_BANNER        equ 0Eh             ; yellow: big title
A_BANNER_CAR    equ 09h             ; light blue: the little car under the title
A_MSG_GOOD      equ 2Fh             ; white on green
A_MSG_BAD       equ 4Fh             ; white on red
A_MSG_INFO      equ 1Fh             ; white on blue
A_MSG_PAUSE     equ 0E0h            ; black on yellow
A_OVER          equ 4Fh             ; white on red: game over box
A_OVER_WIN      equ 4Eh             ; yellow on red: winner line on the game over box
A_ROAD          equ 80h             ; dark grey background = the road
A_BUILDING      equ 03h             ; cyan on black
A_TREE          equ 8Ah             ; light green on the grey road
A_BONUS         equ 8Eh             ; yellow on the grey road
A_FUEL          equ 4Eh             ; yellow on red
A_PERSON        equ 8Bh             ; light cyan on the grey road
A_DEST          equ 2Fh             ; single player target (green)
A_DEST_ALT      equ 0A0h            ; ... its other colour while blinking
A_DEST_P1       equ 0E0h            ; duel: player 1's target (yellow, like the cab)
A_DEST_P2       equ 0CFh            ; duel: player 2's target (red, like the cab)
A_SPRITE_YELLOW equ 8Eh             ; taxi picture (VGA font) on the grey road
A_SPRITE_RED    equ 8Ch
A_TAXI_YELLOW   equ 0E0h            ; text-mode cab: black on yellow
A_TAXI_RED      equ 0CFh            ; text-mode cab: white on light red
A_CAR_LEGEND    equ 89h             ; light blue on grey: car in the legend
