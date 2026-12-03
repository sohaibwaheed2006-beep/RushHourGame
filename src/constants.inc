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
;      On a VGA card LoadGameFont tunes all 16 colours (gamePalette in
;      data.inc): 8 becomes asphalt grey, and the unused 5 and 6 become the
;      brick and sand colours of the buildings.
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
ROW_DRIVER      equ 2               ; driver name
ROW_TAXI        equ 3               ; cab name
ROW_MODE        equ 4               ; game mode
ROW_LEVEL       equ 5               ; level
ROW_SCORE       equ 7               ; score
ROW_TIME        equ 8               ; time left
ROW_TRIPS       equ 9               ; trips
ROW_FUEL        equ 10              ; fuel gauge
ROW_STATUS      equ 12              ; "Pick up a passenger" / "Drop off at ..."
ROW_COMPASS     equ 13              ; "Target :  12 E   3 S"
ROW_MSG         equ 15              ; the message line
ROW_LEGEND      equ 17              ; the "LEGEND" heading
MSG_WIDTH       equ 30              ; characters in the message line
; side panel rows in a two-player duel
R2_MODE         equ 2               ; game mode ("DUEL")
R2_TIME         equ 3               ; time left (shared)
R2_LEVEL        equ 4               ; level (shared)
R2_P1           equ 6               ; player 1 header, its values on the 4 rows below
R2_P2           equ 12              ; player 2 header, its values on the 4 rows below
R2_MSG          equ 18              ; the message line
R2_KEYS         equ 20              ; "P1 ... / P2 ..." key help (2 rows)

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
TILE_CODES      equ 5               ; codes 0..4 have an entry in the tile tables

; ---- picture numbers of road and building cells (cellLook, see BuildLooks) -------
; 0..4 are the tile codes themselves. The pictures from 5 on are only used
; on a VGA card. A building block is drawn as a roof row with a front wall
; below it. Every row has 4 parts: 0 left edge, 1 middle, 2 middle with an
; air conditioner (roof) or a door (wall), 3 right edge.
LOOK_LANE_B     equ 5               ; road with a lane line along the bottom
LOOK_LANE_T     equ 6               ;   ... along the top
LOOK_LANE_R     equ 7               ;   ... along the right side
LOOK_LANE_L     equ 8               ;   ... along the left side
LOOK_ROOF       equ 9               ; 9..16: roofs, 4 parts x 2 colour sets
LOOK_WALL       equ 17              ; 17..24: the front walls below them
LOOK_WALL_OFS   equ 8               ; wall picture = roof picture + 8
COLOUR_SET      equ 4               ; the second colour set starts 4 pictures later

; ---- directions (index into dirDX, dirDY and the taxi picture tables) ------------
DIR_UP          equ 0               ; dirDX = 0,  dirDY = -1
DIR_RIGHT       equ 1               ; dirDX = +1, dirDY = 0
DIR_DOWN        equ 2               ; dirDX = 0,  dirDY = +1
DIR_LEFT        equ 3               ; dirDX = -1, dirDY = 0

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
MODE_CAREER     equ 0               ; clock; every level-up gives +15 s
MODE_TIME       equ 1               ; time attack: 40 s, every drop-off gives +8 s
MODE_ENDLESS    equ 2               ; no clock, but one crash ends the game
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
SC_LEFT         equ 4Bh             ; left arrow
SC_RIGHT        equ 4Dh             ; right arrow
K_ESC           equ 27              ; ASCII codes
K_ENTER         equ 13              ; carriage return
K_BKSP          equ 8               ; backspace
K_SPACE         equ 32              ; space bar

; ---- timing (microseconds, for INT 15h / AH = 86h) ---------------------------------
FRAME_US        equ 40000           ; 40 ms between frames
TONE_MS         equ 50              ; 50 ms per short beep (PlayTone)
US_PER_MS       equ 1000            ; 1 millisecond = 1000 microseconds

; ---- sound: PIT divisor = 1193180 / frequency (bigger number = lower tone) ----------
; musical notes, used in the tune tables of data.inc (C4 = middle C)
NOTE_BUZZ       equ 11932           ; 100 Hz, a low buzz for crashes
NOTE_C3         equ 9122            ; 131 Hz
NOTE_F3         equ 6833            ; 175 Hz
NOTE_A3         equ 5424            ; 220 Hz
NOTE_C4         equ 4561            ; 262 Hz
NOTE_E4         equ 3620            ; 330 Hz
NOTE_G4         equ 3044            ; 392 Hz
NOTE_A4         equ 2712            ; 440 Hz
NOTE_C5         equ 2280            ; 523 Hz
NOTE_D5         equ 2032            ; 587 Hz
NOTE_E5         equ 1810            ; 659 Hz
NOTE_F5         equ 1708            ; 698 Hz
NOTE_G5         equ 1522            ; 784 Hz
NOTE_A5         equ 1356            ; 880 Hz
NOTE_B5         equ 1208            ; 988 Hz
NOTE_C6         equ 1140            ; 1047 Hz
NOTE_E6         equ 905             ; 1319 Hz
NOTE_G6         equ 761             ; 1568 Hz
REST            equ 0               ; divisor 0 = silence (PlayNote only waits)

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
SYM_ARROW_RIGHT equ 10h             ; right
SYM_ARROW_DOWN  equ 1Fh             ; down
SYM_ARROW_LEFT  equ 11h             ; left
BOX_TL          equ 0C9h            ; double-line box (DrawFrame): top-left corner
BOX_TR          equ 0BBh            ;   top-right corner
BOX_BL          equ 0C8h            ;   bottom-left corner
BOX_BR          equ 0BCh            ;   bottom-right corner
BOX_HORIZ       equ 0CDh            ;   horizontal edge
BOX_VERT        equ 0BAh            ;   vertical edge
SEP_LEFT        equ 0C7h            ; panel separator (PanelSeparator): joint on the left border
SEP_RIGHT       equ 0B6h            ;   joint on the right border
SEP_LINE        equ 0C4h            ;   thin horizontal line

; ---- our own pictures on a VGA card (LoadGameFont, gameFont in data.inc) ----------
; LoadGameFont redraws characters 80h..A6h (accented letters the game never
; prints) as 8 x 16 pixel pictures. Most pictures are 2 characters wide
; (16 x 16 pixels, one map cell): the left half has the code below, the right
; half the next code (+1).
FONT_FIRST      equ 80h             ; first character we redraw
FONT_COUNT      equ 39              ; characters 80h..A6h
VGA_CHARS       equ 20              ; bytes in the block taxiCh1 .. targetCh2 (data.inc)
CH_CAB          equ 80h             ; 80h..87h the cab: up, right, down, left (2 each)
CH_CAR          equ 88h             ; 88h..8Fh a traffic car, the same order
CH_TREE         equ 90h             ; tree
CH_COIN         equ 92h             ; $ bonus coin
CH_PUMP         equ 94h             ; fuel pump
CH_PERSON       equ 96h             ; passenger waving for a cab
CH_TARGET       equ 98h             ; drop-off marker
CH_LANE_B       equ 9Ah             ; lane line along the bottom (1 character)
CH_LANE_T       equ 9Bh             ;   ... along the top
CH_LANE_R       equ 9Ch             ;   ... along the right side
CH_LANE_L       equ 9Dh             ;   ... along the left side
CH_ROOF_L       equ 9Eh             ; flat roof: left edge
CH_ROOF_M       equ 9Fh             ;   middle
CH_ROOF_R       equ 0A0h            ;   right edge
CH_ROOF_AC      equ 0A1h            ;   with an air conditioner (2 characters)
CH_WALL_L       equ 0A3h            ; front wall with windows: left edge
CH_WALL_M       equ 0A4h            ;   middle
CH_WALL_R       equ 0A5h            ;   right edge
CH_WALL_DOOR    equ 0A6h            ;   with a door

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
A_SPRITE_RED    equ 8Ch             ; light red taxi picture on the grey road
A_TAXI_YELLOW   equ 0E0h            ; text-mode cab: black on yellow
A_TAXI_RED      equ 0CFh            ; text-mode cab: white on light red
A_CAR_LEGEND    equ 89h             ; light blue on grey: car in the legend
A_PUMP          equ 8Ch             ; VGA: light red fuel pump on the road
A_LANE          equ 87h             ; VGA: light grey lane line on the road
A_ROOF          equ 78h             ; VGA: dark grey lines on a light grey roof
A_WALL_BRICK    equ 51h             ; VGA: dark blue windows on a brick wall (colour 5)
A_WALL_SAND     equ 61h             ; VGA: dark blue windows on a sand wall (colour 6)
