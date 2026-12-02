; ==============================================================================
;  session.inc  -  Session: play a game, save the score, show the report
;  Part of RUSH HOUR - CITY TAXI  (main file: RUSHHOUR.asm)
; ==============================================================================
;
;  WHAT THIS FILE DOES
;    PlaySession runs games until the player goes back to the main menu.
;    After every game it puts the score into the hall of fame and shows the
;    report screen (one player) or the duel report (two players).
;
;  KEY IDEAS
;    * A loop around RunGame: "play again?" = jump back to the start.
;    * In a duel the report shows both players. SelectPlayer makes each of
;      them active in turn, so the same code (ReportColumn) prints both.
;    * MakeWinnerText builds a text from pieces with StrCopy: name + " WINS!".
;
;  PROCEDURES
;    PlaySession     play, save the score, show the report, maybe play again
;    ShowEndScreen   shift report  ->  AL = '1' (drive again) or '2' (menu)
;    ShowDuelReport  both players side by side  ->  AL = '1' rematch, '2' menu
;    ReportColumn    the active player's results in column DL of the duel report
;    MakeWinnerText  winBuf = "<name> WINS!" or "IT IS A DRAW!"
; ==============================================================================

; ------------------------------------------------------------------------------
; PlaySession
;   Purpose : play -> save the score -> show the report -> again?
;   Input   : none (numPlayers, the cab and the mode are already set)
;   Output  : none. Returns when the player chooses the main menu.
;   Calls   : RunGame, RecordScore, ShowEndScreen, SelectPlayer, ShowDuelReport
; ------------------------------------------------------------------------------
PlaySession proc
pls_again:
    call RunGame            ; one complete game
    cmp numPlayers, 2
    je pls_duel

    ; ---- single player ----
    call RecordScore        ; into the hall of fame (if good enough)
    call ShowEndScreen      ; AL = '1' drive again, '2' main menu
    jmp pls_ask

    ; ---- duel: both drivers can enter the hall of fame ----
pls_duel:
    mov al, 1
    call SelectPlayer       ; player 2 active ...
    call RecordScore        ; ... record player 2
    mov al, 0
    call SelectPlayer       ; player 1 active ...
    call RecordScore        ; ... record player 1
    call ShowDuelReport     ; AL = '1' rematch, '2' main menu

pls_ask:
    cmp al, '1'
    je pls_again            ; [1] = play again
    ret
PlaySession endp

; ------------------------------------------------------------------------------
; ShowEndScreen
;   Purpose : the single player report after a game
;   Input   : none (reads the active player, gameOver and newRank)
;   Output  : AL = '1' (drive again) or '2' (main menu; ESC counts as '2')
;   Calls   : ClearScreen, DrawTitleBar, PrintCentered, DrawFrame, PrintStr,
;             GetTaxiName, GetModeName, GetReasonText, PrintNum, StrLen,
;             FlushKeys, WaitKey
; ------------------------------------------------------------------------------
ShowEndScreen proc
    push bx
    push cx
    push dx
    push si
    mov bl, A_SCREEN
    call ClearScreen
    mov si, offset txtReportBar
    call DrawTitleBar
    mov si, offset txtReport
    mov dh, 2
    mov al, 0
    mov ah, 80
    mov bl, A_HEAD
    call PrintCentered
    mov dh, 4               ; the box: corner row 4, column 20
    mov dl, 20
    mov ch, 12              ; inside: 12 rows x 38 columns
    mov cl, 38
    mov bl, A_FRAME
    call DrawFrame

    ; ---- labels in column 24 ----
    mov cl, 0
    mov bl, A_LABEL
    mov dl, 24
    mov dh, 5
    mov si, offset lblDriver
    call PrintStr
    mov dh, 6
    mov si, offset lblTaxi
    call PrintStr
    mov dh, 7
    mov si, offset lblMode
    call PrintStr
    mov dh, 8
    mov si, offset lblResult
    call PrintStr
    mov dh, 10
    mov si, offset lblScore
    call PrintStr
    mov dh, 11
    mov si, offset lblTrips
    call PrintStr
    mov dh, 12
    mov si, offset lblCrashes
    call PrintStr
    mov dh, 13
    mov si, offset lblLevel
    call PrintStr

    ; ---- values in column 34 ----
    mov bl, A_VALUE
    mov dl, 34
    mov dh, 5
    mov si, offset playerName
    call PrintStr
    mov dh, 6
    call GetTaxiName
    call PrintStr
    mov dh, 7
    call GetModeName
    call PrintStr
    mov dh, 8
    mov bl, A_WARN
    call GetReasonText
    call PrintStr
    mov bl, A_HEAD
    mov cl, 6               ; numbers: 6 characters wide
    mov dh, 10
    mov ax, score
    call PrintNum
    mov bl, A_VALUE
    mov dh, 11
    mov ax, trips
    call PrintNum
    mov dh, 12
    mov ax, crashes
    call PrintNum
    mov dh, 13
    mov al, gameLevel       ; AX = gameLevel (a byte, so AH = 0)
    mov ah, 0
    call PrintNum

    ; ---- hall of fame result: #1, another rank, or no entry ----
    mov dh, 15
    cmp newRank, 1
    jne ses_notTop
    mov si, offset txtNewHigh
    mov al, 21
    mov ah, 38
    mov bl, A_GOOD
    call PrintCentered
    jmp ses_options
ses_notTop:
    cmp newRank, 0
    je ses_noRank
    mov si, offset txtRanked    ; "Hall of Fame rank : #" ...
    mov dl, 24
    mov bl, A_GOOD
    mov cl, 0
    call PrintStr
    call StrLen             ; CX = length of that text
    add dl, cl              ; ... and the number right after it
    mov al, newRank
    mov ah, 0
    mov cl, 2
    call PrintNum
    jmp ses_options
ses_noRank:
    mov si, offset txtNoRank
    mov al, 21
    mov ah, 38
    mov bl, A_DIM
    call PrintCentered

    ; ---- the two options and the key ----
ses_options:
    mov cl, 0
    mov bl, A_VALUE
    mov dl, 24
    mov dh, 19
    mov si, offset optAgain
    call PrintStr
    mov dh, 20
    mov si, offset optMenu
    call PrintStr
    call FlushKeys
ses_key:
    call WaitKey
    cmp al, '1'
    je ses_done
    cmp al, '2'
    je ses_done
    cmp al, K_ESC
    jne ses_key             ; any other key: wait again
    mov al, '2'             ; ESC = back to the menu
ses_done:
    pop si
    pop dx
    pop cx
    pop bx
    ret
ShowEndScreen endp

; ------------------------------------------------------------------------------
; ShowDuelReport
;   Purpose : the duel report: both players side by side and the winner
;   Input   : none (reads both player blocks and gameOver)
;   Output  : AL = '1' (rematch) or '2' (main menu; ESC counts as '2').
;             Player 1 is the active player afterwards.
;   Calls   : ClearScreen, DrawTitleBar, PrintCentered, DrawFrame, PrintStr,
;             SelectPlayer, ReportColumn, GetReasonText, MakeWinnerText,
;             FlushKeys, WaitKey
; ------------------------------------------------------------------------------
ShowDuelReport proc
    push bx
    push cx
    push dx
    push si
    mov bl, A_SCREEN
    call ClearScreen
    mov si, offset txtDuelEnd
    call DrawTitleBar
    mov si, offset txtDuelRep
    mov dh, 2
    mov al, 0
    mov ah, 80
    mov bl, A_HEAD
    call PrintCentered
    mov dh, 4               ; the box: corner row 4, column 14
    mov dl, 14
    mov ch, 12              ; inside: 12 rows x 50 columns
    mov cl, 50
    mov bl, A_FRAME
    call DrawFrame

    ; ---- row labels in column 18 ----
    mov cl, 0
    mov bl, A_LABEL
    mov dl, 18
    mov dh, 7
    mov si, offset lblDriver
    call PrintStr
    mov dh, 8
    mov si, offset lblTaxi
    call PrintStr
    mov dh, 10
    mov si, offset lblScore
    call PrintStr
    mov dh, 11
    mov si, offset lblTrips
    call PrintStr
    mov dh, 12
    mov si, offset lblCrashes
    call PrintStr
    mov dh, 14
    mov si, offset lblResult
    call PrintStr

    ; ---- one column per player: player 1 in column 32, player 2 in 48 ----
    mov al, 0
    call SelectPlayer
    mov dl, 32
    call ReportColumn
    mov al, 1
    call SelectPlayer
    mov dl, 48
    call ReportColumn

    ; ---- how it ended and who won ----
    mov dh, 14
    mov dl, 32
    mov bl, A_WARN
    mov cl, 0
    call GetReasonText
    call PrintStr
    call MakeWinnerText     ; also makes player 1 active again
    mov si, offset winBuf
    mov dh, 16
    mov al, 15
    mov ah, 50
    mov bl, A_GOOD
    call PrintCentered

    ; ---- the two options and the key ----
    mov cl, 0
    mov bl, A_VALUE
    mov dl, 24
    mov dh, 19
    mov si, offset optRematch
    call PrintStr
    mov dh, 20
    mov si, offset optMenu
    call PrintStr
    call FlushKeys
sdr_key:
    call WaitKey
    cmp al, '1'
    je sdr_done
    cmp al, '2'
    je sdr_done
    cmp al, K_ESC
    jne sdr_key             ; any other key: wait again
    mov al, '2'             ; ESC = back to the menu
sdr_done:
    pop si
    pop dx
    pop cx
    pop bx
    ret
ShowDuelReport endp

; ------------------------------------------------------------------------------
; ReportColumn
;   Purpose : one column of the duel report for the ACTIVE player
;   Input   : DL = column
;   Output  : none (all registers kept)
;   Calls   : PrintStr, GetTaxiName, PrintNum
; ------------------------------------------------------------------------------
ReportColumn proc
    push ax
    push bx
    push cx
    push dx
    push si
    mov cl, 0
    mov dh, 5               ; "PLAYER 1" / "PLAYER 2" in the cab's colour
    mov si, offset txtPlayer1
    mov bl, A_HEAD
    cmp curPlayer, 0
    je rcol_head
    mov si, offset txtPlayer2
    mov bl, A_WARN
rcol_head:
    call PrintStr
    mov bl, A_VALUE
    mov dh, 7
    mov si, offset playerName
    call PrintStr
    mov dh, 8
    call GetTaxiName
    call PrintStr
    mov cl, 6               ; numbers: 6 characters wide
    mov dh, 10
    mov ax, score
    call PrintNum
    mov dh, 11
    mov ax, trips
    call PrintNum
    mov dh, 12
    mov ax, crashes
    call PrintNum
    pop si
    pop dx
    pop cx
    pop bx
    pop ax
    ret
ReportColumn endp

; ------------------------------------------------------------------------------
; MakeWinnerText
;   Purpose : build the text "<name> WINS!" or "IT IS A DRAW!" in winBuf
;   Input   : none (reads both scores)
;   Output  : none (winBuf filled). Player 1 is the active player afterwards.
;   Calls   : SelectPlayer, StrCopy
;   How     : player 1 is active, player 2's score is read from its save slot
;             with [bx+PO_SCORE]. The CMP sets the flags once; MOV does not
;             change them, so JE and JG both test the same compare.
; ------------------------------------------------------------------------------
MakeWinnerText proc
    push ax
    push bx
    push si
    push di
    mov al, 0
    call SelectPlayer       ; player 1 active, player 2 waits in p2Save
    mov di, offset winBuf   ; DI = where the text is built
    mov ax, score           ; AX = player 1's score
    mov bx, offset p2Save
    cmp ax, [bx+PO_SCORE]   ; compare with player 2's score (signed)
    je mwt_draw
    mov si, offset playerName   ; player 1 has more points ...
    jg mwt_name
    mov si, offset p2Save       ; ... or player 2 has: its name in the slot
    add si, PO_NAME
mwt_name:
    call StrCopy            ; the name, DI stays on its 0 ...
    mov si, offset txtWins
    call StrCopy            ; ... so " WINS!" goes right after it
    jmp mwt_done
mwt_draw:
    mov si, offset txtDraw
    call StrCopy
mwt_done:
    pop di
    pop si
    pop bx
    pop ax
    ret
MakeWinnerText endp
