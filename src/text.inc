; ==============================================================================
;  text.inc  -  All text the game shows (data segment)
;  Part of RUSH HOUR - CITY TAXI  (main file: RUSHHOUR.asm)
; ==============================================================================
;
;  WHAT THIS FILE DOES
;    Keeps every text in one place, so the code only works with addresses
;    ("mov si, offset msgBonus") and a text can be changed without touching
;    the code.
;
;  KEY IDEAS
;    * Every string ends with a 0 byte ("0-terminated", like in C).
;      PrintStr prints characters until it reads that 0.
;    * A block for PrintLines is several strings one after the other and
;      ends with an empty string (a single 0). A line that starts with '#'
;      is printed as a yellow heading (the '#' itself is not shown).
;    * Messages for the side panel are at most 30 characters (MSG_WIDTH).
; ==============================================================================

; ---- title art (main menu and hall of fame) ----------------------------------------
banner1      db  " ____   _   _  ____   _   _     _   _   ___   _   _  ____  ", 0
banner2      db  "|  _ \ | | | |/ ___| | | | |   | | | | / _ \ | | | ||  _ \ ", 0
banner3      db  "| |_) || | | |\___ \ | |_| |   | |_| || | | || | | || |_) |", 0
banner4      db  "|  _ < | |_| | ___) ||  _  |   |  _  || |_| || |_| ||  _ < ", 0
banner5      db  "|_| \_\ \___/ |____/ |_| |_|   |_| |_| \___/  \___/ |_| \_", 5Ch, 0  ; 5Ch = '\'
txtSubtitle  db  "~  C I T Y   T A X I  ~", 0
txtAuthor    db  "COAL Semester Project  -  Muhammad Sohaib & Muntaha Hammad", 0

; ---- main menu ------------------------------------------------------------------
mnuNew       db  "[1]  Start a new shift", 0
mnuDuel      db  "[2]  Two-player duel", 0
mnuFame      db  "[3]  Hall of Fame", 0
mnuDiff      db  "[4]  Difficulty :", 0
mnuHelp      db  "[5]  How to play", 0
mnuExit      db  "[6]  Exit", 0
mnuHint      db  "Press 1 - 6 to choose", 0
txtEasy      db  "EASY  ", 0            ; all 6 characters long, so a
txtMedium    db  "MEDIUM", 0            ; longer old name is overwritten
txtHard      db  "HARD  ", 0

; ---- new game setup (single player) -----------------------------------------------
txtSetupBar  db  "NEW SHIFT  -  DRIVER REGISTRATION", 0
stp1         db  "STEP 1   Who is driving today?", 0
stpName      db  "Type your name (max 10 letters) and press ENTER:", 0
stp2         db  "STEP 2   Pick your cab", 0
optCab1      db  "[1] Yellow Cab   flashy  - tree hit -4, car hit -2", 0
optCab2      db  "[2] Red Cab      sturdy  - tree hit -2, car hit -3", 0
optCab3      db  "[3] Surprise me!", 0
stp3         db  "STEP 3   Pick a game mode", 0
optMode1     db  "[1] Career       beat the clock, every level-up gives +15s", 0
optMode2     db  "[2] Time Attack  start with 40s, every drop-off adds +8s", 0
optMode3     db  "[3] Endless      no clock at all, but one crash ends it", 0
stpGo        db  "All set! Press any key to start your shift...", 0
defaultName  db  "DRIVER", 0
txtYellow    db  "YELLOW CAB", 0
txtRed       db  "RED CAB", 0
txtCareer    db  "CAREER", 0
txtTimeAtk   db  "TIME ATTACK", 0
txtEndless   db  "ENDLESS", 0
txtDuel      db  "DUEL", 0

; ---- two-player duel setup ----------------------------------------------------------
txtDuelBar   db  "TWO-PLAYER DUEL  -  DRIVER REGISTRATION", 0
stpP1        db  "PLAYER 1   drives the YELLOW cab", 0
stpP2        db  "PLAYER 2   drives the RED cab", 0
stpName2     db  "Type a name (max 10 letters) and press ENTER:", 0
defaultP1    db  "PLAYER 1", 0
defaultP2    db  "PLAYER 2", 0
duelInfo     db  "#HOW THE DUEL WORKS", 0          ; a PrintLines block
             db  "  Player 1 :  W A S D  drive      SPACE  pick up / drop off", 0
             db  "  Player 2 :  ARROWS   drive      ENTER  pick up / drop off", 0
             db  "  Same city, same passengers. Most points when the time is up wins!", 0
             db  "  Your target blinks in the colour of YOUR cab (yellow or red).", 0
             db  "  Tap your keys: when both players hold a key, only one repeats.", 0
             db  0                                 ; empty line = end of the block
stpDuelGo    db  "Ready? Press any key to start the duel...", 0

; ---- game screen: title, footer, labels, legend ----------------------------------------
txtTitleBar  db  "RUSH HOUR  ::  CITY TAXI", 0
txtFooter    db  "ARROWS/WASD drive   SPACE pick up/drop off   P pause   M sound   ESC end", 0
lblDriver    db  "Driver :", 0
lblTaxi      db  "Cab    :", 0
lblMode      db  "Mode   :", 0
lblLevel     db  "Level  :", 0
lblScore     db  "Score  :", 0
lblTime      db  "Time   :", 0
lblTrips     db  "Trips  :", 0
lblFuel      db  "Fuel   :", 0
lblTarget    db  "Target :", 0
lblResult    db  "Result :", 0
lblCrashes   db  "Crashes:", 0
lblLegend    db  "LEGEND", 0
lgPassenger  db  "Passenger", 0
lgTarget     db  "Target", 0
lgTraffic    db  "Traffic", 0
lgTree       db  "Tree", 0
lgBonus      db  "Bonus $", 0
lgFuel       db  "Fuel stop", 0
lgBuilding   db  "Building", 0
lgYou        db  "Your cab", 0
txtNoClock   db  "no limit", 0
txtFind      db  "Pick up a passenger  (SPACE)", 0
txtDeliver   db  "Drop off at the green target", 0
txtBlank     db  0                                 ; empty text (used to wipe a field)
txtFooter2   db  "P1: W A S D + SPACE     P2: ARROWS + ENTER     P pause   M sound   ESC end", 0
txtPlayer1   db  "PLAYER 1", 0
txtPlayer2   db  "PLAYER 2", 0
txtFindShort db  "find a passenger", 0
txtStallShrt db  "OUT OF FUEL", 0
txtKeysP1    db  "WASD move   SPACE pick/drop", 0
txtKeysP2    db  "ARROWS move ENTER pick/drop", 0

; ---- messages in the side panel (max 30 characters) ----------------------------------
msgBonus     db  " BONUS CASH!  +10", 0
msgFuel      db  " TANK FULL - FUEL REFILLED", 0
msgLowFuel   db  " LOW FUEL! FIND AN F STATION", 0
msgHitTree   db  " CRASH! YOU HIT A TREE", 0
msgHitCar    db  " CRASH! YOU HIT A CAR", 0
msgHitPerson db  " OUCH! PEDESTRIAN HIT  -5", 0
msgNoOne     db  " NOBODY NEXT TO YOUR CAB", 0
msgPicked    db  " PASSENGER ON BOARD - GO!", 0
msgDropped   db  " DROPPED OFF!  +10", 0
msgTip       db  " FAST DROP! +10 & TIP +5", 0
msgNotHere   db  " THIS IS NOT THE TARGET", 0
msgLevelUp   db  " LEVEL UP! MORE TRAFFIC", 0
msgPaused    db  " PAUSED - P resume, ESC end", 0
msgSoundOn   db  " SOUND ON", 0
msgSoundOff  db  " SOUND OFF", 0
msgStalled   db  " OUT OF FUEL - CAB STALLED", 0

; ---- game over box and the reasons (see GetReasonText) -------------------------------
txtGameOver  db  "G A M E   O V E R", 0
txtPressEnt  db  "press ENTER to continue", 0
rsnTime      db  "TIME IS UP!", 0
rsnCrash     db  "CRASHED IN ENDLESS MODE", 0
rsnBroke     db  "BANKRUPT - SCORE BELOW 0", 0
rsnFuel      db  "OUT OF FUEL!", 0
rsnQuit      db  "SHIFT ENDED BY DRIVER", 0

; ---- end of shift report and duel report --------------------------------------------
txtReportBar db  "END OF SHIFT", 0
txtReport    db  "S H I F T   R E P O R T", 0
txtNewHigh   db  "***  NEW HIGH SCORE!  ***", 0
txtRanked    db  "Hall of Fame rank : #", 0
txtNoRank    db  "No Hall of Fame entry this time", 0
optAgain     db  "[1] Drive again (same cab & mode)", 0
optMenu      db  "[2] Back to main menu", 0
txtDuelEnd   db  "END OF DUEL", 0
txtDuelRep   db  "D U E L   R E P O R T", 0
optRematch   db  "[1] Rematch (same drivers)", 0
txtWins      db  " WINS!", 0
txtDraw      db  "IT IS A DRAW!", 0

; ---- hall of fame screen ---------------------------------------------------------------
txtFameTitle db  "*  H A L L   O F   F A M E  *", 0
txtFameHead  db  "RANK   DRIVER          SCORE", 0
txtFameEmpty db  "No legends yet - be the first!", 0
txtAnyKey    db  "Press any key to go back", 0

; ---- how to play: a PrintLines block ('#' = heading, ends with an empty line) ----------
txtHelpBar   db  "HOW TO PLAY", 0
helpText     db  "#GOAL", 0
             db  "  Pick up passengers and drop them at the green target. Earn points!", 0
             db  " ", 0
             db  "#CONTROLS", 0
             db  "  Arrow keys / W A S D ...... drive your cab", 0
             db  "  SPACE ..................... pick up  (stand NEXT to a passenger)", 0
             db  "                              drop off (stand ON the target)", 0
             db  "  P pause      M sound on/off      ESC end the shift", 0
             db  " ", 0
             db  "#TWO-PLAYER DUEL", 0
             db  "  Player 1: W A S D + SPACE           Player 2: ARROWS + ENTER", 0
             db  "  Your target blinks in your cab colour. Most points at the end wins!", 0
             db  " ", 0
             db  "#SCORING", 0
             db  "  Start 20   Drop-off +10   Fast drop-off (under 20s) +5   Cash $ +10", 0
             db  "  Pedestrian -5   Yellow cab: tree -4 car -2   Red cab: tree -2 car -3", 0
             db  " ", 0
             db  "#RULES", 0
             db  "  Every move burns fuel. Drive over an F station to refill.", 0
             db  "  Every 3 drop-offs = level up: more and faster traffic.", 0
             db  "  The shift ends when time runs out, fuel is empty or score < 0.", 0
             db  "  Endless mode has no clock, but a single crash ends the shift.", 0
             db  0                                 ; end of the block
