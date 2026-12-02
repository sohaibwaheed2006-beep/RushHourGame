; ==============================================================================
;  menus.inc  -  Menus: title screen, game setup, help and hall of fame
;  Part of RUSH HOUR - CITY TAXI  (main file: RUSHHOUR.asm)
; ==============================================================================
;
;  WHAT THIS FILE DOES
;    The screens the player sees before a game starts, plus small helpers
;    that return the name of the difficulty, cab, mode or game-over reason.
;
;  KEY IDEAS
;    * A menu = draw the screen, then wait for a key (WaitKey, INT 16h) and
;      compare it with '1', '2' ... until a valid key comes.
;    * The GetxxxName helpers return the ADDRESS of a text in SI
;      ("mov si, offset txtEasy"); PrintStr then prints it.
;    * MOV does not change the flags. So one CMP can feed two jumps with a
;      MOV in between (GetDiffName, GetModeName).
;    * ReadName stores the typed letters with base + index addressing:
;      [bx+si] = buffer address + letter number.
;
;  PROCEDURES
;    MainMenu         draws the title screen and waits for a key  ->  AL = key
;    DrawBanner       big "RUSH HOUR" title on rows 1..8
;    CycleDifficulty  easy -> medium -> hard -> easy ...
;    GetDiffName      SI = name of the difficulty ("EASY", "MEDIUM", "HARD")
;    GetTaxiName      SI = name of the active player's cab
;    GetModeName      SI = name of the game mode ("CAREER" ... "DUEL")
;    GetReasonText    SI = why the game ended (from gameOver)
;    NewGameSetup     single player: asks for name, cab and game mode
;    DuelSetup        duel: names of both players (P1 yellow cab, P2 red cab)
;    ReadName         the player types a name at screen position DH,DL
;    ShowLeaderboard  the hall of fame screen (top 10 drivers)
;    ShowHelp         the "how to play" screen
; ==============================================================================

; ------------------------------------------------------------------------------
; MainMenu
;   Purpose : draw the title screen with the menu and wait for a key
;   Input   : none
;   Output  : AL = ASCII code of the key, AH = scan code
;   Calls   : ClearScreen, DrawBanner, DrawFrame, PrintStr, GetDiffName,
;             PrintCentered, FlushKeys, WaitKey, PlayTune
; ------------------------------------------------------------------------------
MainMenu proc
    push bx                 ; save the registers we use (AX is the result)
    push cx
    push dx
    push si
    mov bl, A_SCREEN        ; a clean screen
    call ClearScreen
    call DrawBanner         ; the big title

    ; ---- the menu box ----
    mov dh, 10              ; corner row 10, column 22
    mov dl, 22
    mov ch, 8               ; inside: 8 rows x 34 columns
    mov cl, 34
    mov bl, A_FRAME
    call DrawFrame

    ; ---- the 6 menu lines, rows 11..16 ----
    mov bl, A_VALUE         ; menu text colour
    mov cl, 0               ; no padding
    mov dl, 26              ; all lines start in column 26
    mov dh, 11
    mov si, offset mnuNew   ; [1] new shift
    call PrintStr
    mov dh, 12
    mov si, offset mnuDuel  ; [2] duel
    call PrintStr
    mov dh, 13
    mov si, offset mnuFame  ; [3] hall of fame
    call PrintStr
    mov dh, 14
    mov si, offset mnuDiff  ; [4] difficulty
    call PrintStr
    mov dh, 15
    mov si, offset mnuHelp  ; [5] how to play
    call PrintStr
    mov dh, 16
    mov si, offset mnuExit  ; [6] exit
    call PrintStr

    ; ---- the current difficulty next to item [4] ----
    mov dh, 14
    mov dl, 44
    mov bl, A_HEAD
    call GetDiffName        ; SI = "EASY" / "MEDIUM" / "HARD"
    call PrintStr

    ; ---- hint inside the box, credits at the bottom ----
    mov si, offset mnuHint  ; "Press 1 - 6 to choose"
    mov dh, 18
    mov al, 23              ; centred inside the box (columns 23..56)
    mov ah, 34
    mov bl, A_DIM
    call PrintCentered
    mov si, offset txtAuthor    ; the credits line
    mov dh, 23
    mov al, 0               ; centred across the whole screen
    mov ah, 80
    mov bl, A_DIM
    call PrintCentered

    ; ---- wait for the choice ----
    call FlushKeys          ; forget keys pressed earlier
    call WaitKey            ; AL = pressed key
    mov si, offset tuneClick    ; a click (PlayTune keeps AX = the key)
    call PlayTune
    pop si                  ; restore in reverse order
    pop dx
    pop cx
    pop bx
    ret
MainMenu endp

; ------------------------------------------------------------------------------
; DrawBanner
;   Purpose : big "RUSH HOUR" title on rows 1..5, subtitle on row 7 and a
;             little road with a cab and a car on row 8
;   Input   : none
;   Output  : none (all registers kept)
;   Calls   : PrintStr, PrintCentered, FillChars, PutChar
; ------------------------------------------------------------------------------
DrawBanner proc
    push ax                 ; save the registers we use
    push bx
    push cx
    push dx
    push si

    ; ---- 5 lines of title art from column 10 ----
    mov bl, A_BANNER        ; title colour
    mov cl, 0               ; no padding
    mov dl, 10
    mov dh, 1
    mov si, offset banner1  ; one line of the big letters per row
    call PrintStr
    mov dh, 2
    mov si, offset banner2
    call PrintStr
    mov dh, 3
    mov si, offset banner3
    call PrintStr
    mov dh, 4
    mov si, offset banner4
    call PrintStr
    mov dh, 5
    mov si, offset banner5
    call PrintStr
    mov si, offset txtSubtitle  ; "~  C I T Y   T A X I  ~"
    mov dh, 7
    mov al, 0               ; centred across all 80 columns
    mov ah, 80
    mov bl, A_KEY
    call PrintCentered

    ; ---- a little road with a cab and a car under the title ----
    mov dh, 8
    mov dl, 10
    mov cl, 59              ; 59 characters of road
    mov al, BOX_HORIZ       ; a double line as the road
    mov ah, A_DIM
    call FillChars
    mov dl, 24
    mov al, taxiCh1[1]      ; the cab facing right (index 1 = DIR_RIGHT)
    mov ah, cabAttr1        ; in the yellow cab's colour
    call PutChar
    inc dl
    mov al, taxiCh2[1]      ; right half of the cab
    call PutChar
    mov dl, 50
    mov al, SYM_CAR         ; a blue traffic car
    mov ah, A_BANNER_CAR
    call PutChar
    inc dl
    call PutChar            ; (a car is 2 of the same character)
    pop si                  ; restore in reverse order
    pop dx
    pop cx
    pop bx
    pop ax
    ret
DrawBanner endp

; ------------------------------------------------------------------------------
; CycleDifficulty
;   Purpose : next difficulty: easy -> medium -> hard -> easy ...
;   Input   : none
;   Output  : none (difficulty changed)
; ------------------------------------------------------------------------------
CycleDifficulty proc
    inc difficulty          ; the next one
    cmp difficulty, DIFF_COUNT
    jb cyd_ok               ; still 0..2: fine
    mov difficulty, 0       ; past "hard": back to "easy"
cyd_ok:
    ret
CycleDifficulty endp

; ------------------------------------------------------------------------------
; GetDiffName
;   Purpose : the name of the difficulty
;   Input   : none (reads difficulty)
;   Output  : SI = "EASY", "MEDIUM" or "HARD"
;   How     : MOV does not change the flags, so one CMP feeds both jumps
; ------------------------------------------------------------------------------
GetDiffName proc
    mov si, offset txtEasy
    cmp difficulty, 1
    jb gdn_done             ; 0 -> easy
    mov si, offset txtMedium
    je gdn_done             ; 1 -> medium (flags still from the CMP)
    mov si, offset txtHard  ; 2 -> hard
gdn_done:
    ret
GetDiffName endp

; ------------------------------------------------------------------------------
; GetTaxiName
;   Purpose : the name of the active player's cab
;   Input   : none (reads taxiType)
;   Output  : SI = "YELLOW CAB" or "RED CAB"
; ------------------------------------------------------------------------------
GetTaxiName proc
    mov si, offset txtYellow    ; guess yellow ...
    cmp taxiType, CAB_YELLOW
    je gtn_done             ; ... right: done
    mov si, offset txtRed   ; else red
gtn_done:
    ret
GetTaxiName endp

; ------------------------------------------------------------------------------
; GetModeName
;   Purpose : the name of the game mode
;   Input   : none (reads gameMode)
;   Output  : SI = "CAREER", "TIME ATTACK", "ENDLESS" or "DUEL"
; ------------------------------------------------------------------------------
GetModeName proc
    mov si, offset txtCareer
    cmp gameMode, MODE_TIME
    jb gmn_done             ; 0 -> career
    mov si, offset txtTimeAtk
    je gmn_done             ; 1 -> time attack (flags still from the CMP)
    mov si, offset txtEndless
    cmp gameMode, MODE_ENDLESS
    je gmn_done             ; 2 -> endless
    mov si, offset txtDuel  ; 3 -> duel
gmn_done:
    ret
GetModeName endp

; ------------------------------------------------------------------------------
; GetReasonText
;   Purpose : the text that says why the game ended
;   Input   : none (reads gameOver = END_xxx)
;   Output  : SI = the reason text
; ------------------------------------------------------------------------------
GetReasonText proc
    mov si, offset rsnTime  ; "TIME IS UP!"
    cmp gameOver, END_TIME
    je grt_done
    mov si, offset rsnCrash ; "CRASHED IN ENDLESS MODE"
    cmp gameOver, END_CRASH
    je grt_done
    mov si, offset rsnBroke ; "BANKRUPT - SCORE BELOW 0"
    cmp gameOver, END_BROKE
    je grt_done
    mov si, offset rsnFuel  ; "OUT OF FUEL!"
    cmp gameOver, END_FUEL
    je grt_done
    mov si, offset rsnQuit  ; anything else = ended by the player
grt_done:
    ret
GetReasonText endp

; ------------------------------------------------------------------------------
; NewGameSetup
;   Purpose : single player registration: name, cab and game mode
;   Input   : none
;   Output  : none (sets playerName, taxiType, taxiAttr, destAttr, gameMode)
;   Calls   : ClearScreen, DrawTitleBar, PrintStr, FillChars, ReadName,
;             WaitKey, Random, PrintCentered
;   Steps   : 1. type the name        2. pick the cab (1, 2 or 3 = random)
;             3. pick the game mode   4. wait for a key to start
; ------------------------------------------------------------------------------
NewGameSetup proc
    push ax                 ; save the registers we use
    push bx
    push cx
    push dx
    push si
    mov bl, A_SCREEN        ; a clean screen
    call ClearScreen
    mov si, offset txtSetupBar  ; title bar text
    call DrawTitleBar

    ; ---- step 1 : name ----
    mov cl, 0               ; no padding
    mov dh, 3
    mov dl, 4
    mov bl, A_HEAD
    mov si, offset stp1     ; "STEP 1   Who is driving today?"
    call PrintStr
    mov dh, 5
    mov dl, 6
    mov bl, A_LABEL
    mov si, offset stpName  ; "Type your name ..."
    call PrintStr
    mov dh, 6               ; blue input strip, 12 characters wide
    mov dl, 6
    mov cl, 12
    mov al, ' '
    mov ah, A_INPUT
    call FillChars
    mov dl, 7               ; the name is typed from column 7
    mov bx, offset playerName   ; BX = where the name goes
    mov si, offset defaultName  ; SI = "DRIVER" if nothing is typed
    call ReadName
    mov destAttr, A_DEST    ; single player target = green

    ; ---- step 2 : cab ----
    mov cl, 0
    mov dh, 9
    mov dl, 4
    mov bl, A_HEAD
    mov si, offset stp2     ; "STEP 2   Pick your cab"
    call PrintStr
    mov bl, A_VALUE
    mov dl, 6
    mov dh, 11
    mov si, offset optCab1  ; [1] Yellow Cab
    call PrintStr
    mov dh, 12
    mov si, offset optCab2  ; [2] Red Cab
    call PrintStr
    mov dh, 13
    mov si, offset optCab3  ; [3] Surprise me!
    call PrintStr
ngs_cabKey:
    call WaitKey            ; AL = the key
    cmp al, '1'
    je ngs_yellow
    cmp al, '2'
    je ngs_red
    cmp al, '3'
    jne ngs_cabKey          ; any other key: wait again
    mov bx, 2               ; [3] surprise: Random gives 0 or 1
    call Random
    cmp ax, 0
    je ngs_yellow           ; 0 = yellow, 1 = red
ngs_red:
    mov taxiType, CAB_RED
    mov al, cabAttr2        ; the red cab's colour
    mov taxiAttr, al
    mov dh, 12              ; the line to highlight
    mov si, offset optCab2
    jmp ngs_cabMark
ngs_yellow:
    mov taxiType, CAB_YELLOW
    mov al, cabAttr1        ; the yellow cab's colour
    mov taxiAttr, al
    mov dh, 11              ; the line to highlight
    mov si, offset optCab1
ngs_cabMark:
    mov dl, 6               ; print the chosen line again, highlighted
    mov bl, A_HILITE
    mov cl, 0
    call PrintStr

    ; ---- step 3 : game mode ----
    mov dh, 16
    mov dl, 4
    mov bl, A_HEAD
    mov si, offset stp3     ; "STEP 3   Pick a game mode"
    call PrintStr
    mov bl, A_VALUE
    mov dl, 6
    mov dh, 18
    mov si, offset optMode1 ; [1] Career
    call PrintStr
    mov dh, 19
    mov si, offset optMode2 ; [2] Time Attack
    call PrintStr
    mov dh, 20
    mov si, offset optMode3 ; [3] Endless
    call PrintStr
ngs_modeKey:
    call WaitKey            ; AL = the key
    cmp al, '1'
    jb ngs_modeKey          ; below '1' or above '3': wait again
    cmp al, '3'
    ja ngs_modeKey
    sub al, '1'             ; '1'..'3'  ->  0..2 = MODE_CAREER .. MODE_ENDLESS
    mov gameMode, al
    mov dh, 18              ; highlight the chosen line: row 18 + mode
    add dh, al
    mov si, offset optMode1
    cmp al, 1
    jb ngs_modeMark         ; mode 0
    mov si, offset optMode2
    je ngs_modeMark         ; flags still from "cmp al, 1"
    mov si, offset optMode3 ; mode 2
ngs_modeMark:
    mov dl, 6               ; print the chosen line again, highlighted
    mov bl, A_HILITE
    mov cl, 0
    call PrintStr

    ; ---- step 4 : ready ----
    mov si, offset stpGo    ; "All set! Press any key ..."
    mov dh, 23
    mov al, 0               ; centred across all 80 columns
    mov ah, 80
    mov bl, A_GOOD
    call PrintCentered
    call WaitKey            ; any key starts the shift
    pop si                  ; restore in reverse order
    pop dx
    pop cx
    pop bx
    pop ax
    ret
NewGameSetup endp

; ------------------------------------------------------------------------------
; DuelSetup
;   Purpose : two-player registration: both names (player 1 always drives
;             the yellow cab, player 2 the red one)
;   Input   : none
;   Output  : none (sets playerName, name2, gameMode = MODE_DUEL, and the
;             cab of player 1. Player 2's block is made in ResetGame.)
;   Calls   : ClearScreen, DrawTitleBar, PrintStr, FillChars, ReadName,
;             PrintLines, PrintCentered, WaitKey
; ------------------------------------------------------------------------------
DuelSetup proc
    push ax                 ; save the registers we use
    push bx
    push cx
    push dx
    push si
    mov bl, A_SCREEN        ; a clean screen
    call ClearScreen
    mov si, offset txtDuelBar   ; title bar text
    call DrawTitleBar

    ; ---- player 1: name into playerName ----
    mov cl, 0               ; no padding
    mov dh, 3
    mov dl, 4
    mov bl, A_HEAD          ; in yellow
    mov si, offset stpP1    ; "PLAYER 1   drives the YELLOW cab"
    call PrintStr
    mov dh, 5
    mov dl, 6
    mov bl, A_LABEL
    mov si, offset stpName2 ; "Type a name ..."
    call PrintStr
    mov dh, 6               ; blue input strip
    mov dl, 6
    mov cl, 12
    mov al, ' '
    mov ah, A_INPUT
    call FillChars
    mov dl, 7               ; typed from column 7
    mov bx, offset playerName   ; BX = where the name goes
    mov si, offset defaultP1    ; SI = "PLAYER 1" if nothing is typed
    call ReadName

    ; ---- player 2: name into name2 ----
    mov cl, 0
    mov dh, 9
    mov dl, 4
    mov bl, A_WARN          ; in red
    mov si, offset stpP2    ; "PLAYER 2   drives the RED cab"
    call PrintStr
    mov dh, 11
    mov dl, 6
    mov bl, A_LABEL
    mov si, offset stpName2 ; "Type a name ..."
    call PrintStr
    mov dh, 12              ; blue input strip
    mov dl, 6
    mov cl, 12
    mov al, ' '
    mov ah, A_INPUT
    call FillChars
    mov dl, 7
    mov bx, offset name2        ; BX = where the name goes
    mov si, offset defaultP2    ; SI = "PLAYER 2" if nothing is typed
    call ReadName

    ; ---- rules of the duel ----
    mov si, offset duelInfo ; a block of lines (PrintLines)
    mov dh, 15
    mov dl, 4
    mov bl, A_LABEL
    call PrintLines
    mov si, offset stpDuelGo    ; "Ready? Press any key ..."
    mov dh, 23
    mov al, 0
    mov ah, 80
    mov bl, A_GOOD
    call PrintCentered

    ; ---- fixed cabs: player 1 yellow (here), player 2 red (in ResetGame) ----
    mov gameMode, MODE_DUEL
    mov taxiType, CAB_YELLOW
    mov al, cabAttr1        ; the yellow cab's colour
    mov taxiAttr, al
    mov destAttr, A_DEST_P1 ; player 1's target colour
    call WaitKey            ; any key starts the duel
    pop si                  ; restore in reverse order
    pop dx
    pop cx
    pop bx
    pop ax
    ret
DuelSetup endp

; ------------------------------------------------------------------------------
; ReadName
;   Purpose : let the player type a name (letters, BACKSPACE, ENTER)
;   Input   : BX = name buffer (NAME_LEN bytes, at most NAME_CHARS letters)
;             SI = name to use when nothing is typed
;             DH,DL = screen position of the first letter
;   Output  : none (all registers kept). The buffer holds the 0-terminated name.
;   Calls   : PutChar, WaitKey, PrintStr
;   Steps   : 1. fill the buffer with 0
;             2. loop: show a '_' cursor, wait for a key
;                  letter    -> store it in [bx+si], show it
;                  BACKSPACE -> remove the last letter
;                  ENTER     -> finished
;             3. nothing typed -> copy the default name and show it
; ------------------------------------------------------------------------------
ReadName proc
    push ax                 ; save the registers we use
    push bx
    push cx
    push dx
    push si
    push di
    mov di, si              ; DI = default name (SI is needed as index)

    ; ---- 1. wipe the old name ----
    xor si, si              ; SI = 0
rn_clear:
    mov byte ptr [bx+si], 0 ; buffer[si] = 0
    inc si
    cmp si, NAME_LEN
    jb rn_clear             ; all NAME_LEN bytes

    ; ---- 2. typing loop ----
    xor cx, cx              ; CX = letters typed so far
rn_cursor:
    push dx                 ; keep the start position
    add dl, cl              ; column after the last letter
    mov al, '_'
    mov ah, A_INPUT
    call PutChar            ; draw the cursor there
    pop dx
rn_key:
    call WaitKey            ; AL = the key
    cmp al, K_ENTER
    je rn_enter             ; ENTER: finished
    cmp al, K_BKSP
    je rn_back              ; BACKSPACE: delete a letter
    cmp al, ' '
    jb rn_key               ; ignore other control keys (below ' ')
    cmp al, '~'
    ja rn_key               ; ignore keys above '~'
    cmp cx, NAME_CHARS
    jae rn_key              ; the name is full
    mov si, cx              ; SI = letter number
    mov [bx+si], al         ; buffer[letter number] = the letter
    push dx
    add dl, cl              ; column of this letter
    mov ah, A_INPUT
    call PutChar            ; echo the letter (over the cursor)
    pop dx
    inc cx                  ; one letter more
    jmp rn_cursor
rn_back:
    cmp cx, 0
    je rn_key               ; nothing to delete
    push dx
    add dl, cl              ; column of the cursor
    mov al, ' '
    mov ah, A_INPUT
    call PutChar            ; remove the cursor
    pop dx
    dec cx                  ; one letter less
    mov si, cx
    mov byte ptr [bx+si], 0 ; remove the last letter from the buffer
    jmp rn_cursor           ; the cursor moves back one place
rn_enter:
    push dx
    add dl, cl              ; column of the cursor
    mov al, ' '
    mov ah, A_INPUT
    call PutChar            ; remove the cursor
    pop dx
    cmp cx, 0
    jne rn_done             ; something was typed: finished

    ; ---- 3. nothing typed -> copy the default name ----
    xor si, si              ; SI = 0
rn_default:
    mov al, [di]            ; one character of the default name ...
    mov [bx+si], al         ; ... into the buffer
    inc di
    inc si
    cmp al, 0
    jne rn_default          ; until the 0 has been copied too
    mov si, bx              ; and show it in the input field
    mov bl, A_INPUT
    mov cl, 0
    call PrintStr
rn_done:
    pop di                  ; restore in reverse order
    pop si
    pop dx
    pop cx
    pop bx
    pop ax
    ret
ReadName endp

; ------------------------------------------------------------------------------
; ShowLeaderboard
;   Purpose : the hall of fame screen: rank, name and score of the top 10
;   Input   : none (reads lbCount, lbNames, lbScores)
;   Output  : none (all registers kept). Returns after any key.
;   Calls   : ClearScreen, DrawBanner, PrintCentered, DrawFrame, PrintStr,
;             PrintNum, FlushKeys, WaitKey
;   How     : entry i is on screen row 13 + i.
;             name  = lbNames  + i * 12   (NAME_LEN bytes per name)
;             score = lbScores + i * 2    (one word per score)
; ------------------------------------------------------------------------------
ShowLeaderboard proc
    push ax                 ; save the registers we use
    push bx
    push cx
    push dx
    push si
    push di
    mov bl, A_SCREEN        ; a clean screen
    call ClearScreen
    call DrawBanner         ; the big title
    mov si, offset txtFameTitle ; "*  H A L L   O F   F A M E  *"
    mov dh, 10
    mov al, 0               ; centred across all 80 columns
    mov ah, 80
    mov bl, A_HEAD
    call PrintCentered
    mov dh, 11              ; the box: corner row 11, column 20
    mov dl, 20
    mov ch, 11              ; inside: 11 rows x 38 columns
    mov cl, 38
    mov bl, A_FRAME
    call DrawFrame
    mov dh, 12              ; column headings
    mov dl, 24
    mov bl, A_KEY
    mov cl, 0
    mov si, offset txtFameHead  ; "RANK   DRIVER          SCORE"
    call PrintStr
    cmp lbCount, 0
    jne slb_list            ; there are entries: list them
    mov si, offset txtFameEmpty ; empty table: one line of text
    mov dh, 16
    mov al, 21              ; centred inside the box
    mov ah, 38
    mov bl, A_DIM
    call PrintCentered
    jmp slb_wait

    ; ---- one row per entry ----
slb_list:
    xor di, di              ; DI = entry number i
slb_row:
    mov ax, di              ; AL = i
    cmp al, lbCount
    jae slb_wait            ; all entries shown
    mov dh, 13              ; screen row = 13 + i
    add dh, al
    mov bl, A_HEAD          ; gold for #1, white for #2-3, grey for the rest
    cmp al, 0
    je slb_draw
    mov bl, A_VALUE
    cmp al, 3
    jb slb_draw
    mov bl, A_LABEL
slb_draw:
    inc ax                  ; rank = i + 1
    mov dl, 25
    mov cl, 3               ; 3 characters wide
    call PrintNum
    mov ax, di              ; name = lbNames + i * 12
    mov cl, NAME_LEN
    mul cl                  ; AX = AL * CL
    mov si, offset lbNames
    add si, ax              ; SI = address of name i
    mov dl, 31
    mov cl, 0
    call PrintStr
    mov si, di              ; score = lbScores[i * 2]
    shl si, 1               ; * 2 because every score is a word
    mov ax, lbScores[si]
    mov dl, 47
    mov cl, 6               ; 6 characters wide
    call PrintNum
    inc di                  ; the next entry
    jmp slb_row

    ; ---- wait for a key ----
slb_wait:
    mov si, offset txtAnyKey    ; "Press any key to go back"
    mov dh, 24
    mov al, 0
    mov ah, 80
    mov bl, A_DIM
    call PrintCentered
    call FlushKeys          ; forget keys pressed earlier
    call WaitKey            ; any key: back to the menu
    pop di                  ; restore in reverse order
    pop si
    pop dx
    pop cx
    pop bx
    pop ax
    ret
ShowLeaderboard endp

; ------------------------------------------------------------------------------
; ShowHelp
;   Purpose : the "how to play" screen
;   Input   : none
;   Output  : none (all registers kept). Returns after any key.
;   Calls   : ClearScreen, DrawTitleBar, PrintLines, PrintCentered,
;             FlushKeys, WaitKey
; ------------------------------------------------------------------------------
ShowHelp proc
    push ax                 ; save the registers we use
    push bx
    push dx
    push si
    mov bl, A_SCREEN        ; a clean screen
    call ClearScreen
    mov si, offset txtHelpBar   ; "HOW TO PLAY" in the title bar
    call DrawTitleBar
    mov si, offset helpText ; the whole help text is one PrintLines block
    mov dh, 2
    mov dl, 4
    mov bl, A_LABEL
    call PrintLines
    mov si, offset txtAnyKey    ; "Press any key to go back"
    mov dh, 24
    mov al, 0
    mov ah, 80
    mov bl, A_DIM
    call PrintCentered
    call FlushKeys          ; forget keys pressed earlier
    call WaitKey            ; any key: back to the menu
    pop si                  ; restore in reverse order
    pop dx
    pop bx
    pop ax
    ret
ShowHelp endp
