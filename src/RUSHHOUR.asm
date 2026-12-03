; ==============================================================================
;
;        R U S H   H O U R   -   C I T Y   T A X I          (main file)
;
;   Semester project : Computer Organization & Assembly Language (COAL)
;   Group            : Muhammad Sohaib  (FA24-BSE-104)
;                      Muntaha Hammad   (<ROLL NO>)
;   Institution      : COMSATS University Islamabad, Wah Campus
;   Assembler        : emu8086  (8086 real mode, DOS .EXE, small model)
;
;   THE GAME
;     Drive a taxi through a 20 x 20 city: pick passengers up, drop them at
;     their target, dodge traffic, trees and pedestrians, grab bonus cash and
;     watch the fuel. One player (3 modes) or two players on one keyboard.
;
;   HOW TO BUILD
;     emu8086: file > open this file (do not paste it into a new window), then
;     "compile". The .inc files must stay in this folder. Takes a few minutes.
;
;   FILES  (in the order they are included)
;     constants.inc  names for numbers (EQU): sizes, cell codes, rules, colours
;     data.inc       variables and tables: map, player blocks, hall of fame
;     text.inc       every text the game shows
;     screen.inc     low-level screen output (video memory at B800h)
;     vectors.inc    our own interrupt INT 60h (interrupt vector table)
;     menus.inc      title screen, game setup, help, hall of fame screen
;     session.inc    play -> save score -> report -> play again?
;     gameloop.inc   the frame loop: clock, keyboard, game rules
;     logic.inc      driving, crashes, pick-up / drop-off, levels
;     world.inc      the city: map cells, traffic, passengers, bonus cash
;     players.inc    two-player support (switching the active player)
;     render.inc     drawing the city and everything on it
;     hud.inc        the side panel and the game over box
;     scores.inc     hall of fame: sorted top 10, saved to a file
;     utils.inc      random numbers, keyboard, sound
;
;   HOW THE PROGRAM FLOWS
;     main
;       start-up : InitScreen, BuildLooks, InstallGameInt, SeedRandom, LoadScores
;       loop     : MainMenu returns a key, then
;                    [1] NewGameSetup -> PlaySession     [4] CycleDifficulty
;                    [2] DuelSetup    -> PlaySession     [5] ShowHelp
;                    [3] ShowLeaderboard                 [6] leave the loop
;       exit     : RemoveGameInt, text mode, back to DOS
;
;     PlaySession  RunGame -> RecordScore -> ShowEndScreen / ShowDuelReport,
;                  and again while the player presses [1]
;
;     RunGame      one frame = CoolDown, UpdateClock, HandleInput,
;                  MoveTraffic (every few frames), DrawBoard / DrawHUD (only
;                  when something changed), CheckRules, FrameDelay (40 ms)
;
;   WHERE TO FIND WHAT  (file / procedure)
;     Video memory B800h ......... screen.inc   CalcVidOfs, PrintStr, ClearScreen
;     Own interrupt + IVT ........ vectors.inc  InstallGameInt, GameIntHandler
;     Parameters on the stack .... vectors.inc  SetIntVector  ([bp+4..8], RET 6)
;     PUSHF / IRET by hand ....... screen.inc   PutChar
;     Game loop .................. gameloop.inc RunGame
;     Keyboard without waiting ... gameloop.inc HandleInput   (INT 16h, AH = 01h)
;     Keyboard, wait for a key ... utils.inc    WaitKey       (INT 16h, AH = 00h)
;     Clock / seconds ............ gameloop.inc UpdateClock   (INT 21h, AH = 2Ch)
;     Delay between frames ....... gameloop.inc FrameDelay    (INT 15h, AH = 86h)
;     Random numbers ............. utils.inc    SeedRandom, Random
;     Sound (PC speaker, ports) .. utils.inc    PlayTone, PlayNote (ports 42h, 43h, 61h)
;     Sound effects (LODSW) ...... utils.inc    PlayTune      (tune tables in data.inc)
;     File handling .............. scores.inc   LoadScores, SaveScores (INT 21h)
;     Sorting (sorted insert) .... scores.inc   InsertScore
;     2D array (the map) ......... world.inc    CellIndex     (y * 20 + x)
;     Collision detection ........ world.inc    IsOccupied
;     Look-up tables ............. render.inc   DrawBoard     (tileCh1, tileAttr)
;     REP MOVSB (copy a block) ... players.inc  SelectPlayer
;     REP STOSW (fill) ........... screen.inc   ClearScreen, FillChars
;     LODSB / STOSW (strings) .... screen.inc   PrintStr
;     MUL ........................ screen.inc   CalcVidOfs, world.inc CellIndex
;     DIV ........................ screen.inc   PrintNum, logic.inc CheckLevelUp
;     Carry flag as a result ..... players.inc  NearOther     (STC / CLC)
;     VGA font (game pictures) ... screen.inc   LoadGameFont  (INT 10h, AX = 1100h)
;     VGA colours (palette) ...... screen.inc   SetGamePalette (INT 10h, AX = 1002h, 1012h)
;     Neighbour rules (2D map) ... render.inc   BuildLooks, LaneSide, WallLook
;
;   CONVENTIONS  (the same in every file)
;     - Screen position : DH = row (0..24), DL = column (0..79)
;     - Map cell        : BL = x (0..19),   BH = y (0..19)
;     - Parameters are passed in registers; each procedure header says which.
;       Only SetIntVector (vectors.inc) takes its parameters on the stack.
;     - Every procedure PUSHes the registers it changes at the start and POPs
;       them in reverse order at the end (the stack is last in, first out),
;       except the registers it returns a result in.
;     - DS = ES = data segment. A routine that writes to the screen points ES
;       at video memory itself and restores ES before it returns.
;     - Labels inside a procedure start with a short form of its name
;       (rg_ = RunGame, mv_ = MoveTaxi ...) because emu8086 labels are global.
;     - Every procedure header has the same parts: Purpose, Input, Output,
;       and where useful Calls, Steps (or Rules) and How.
; ==============================================================================

; .model small : one code segment and one data segment (up to 64 KB each)
; .stack 200h  : 512 bytes of stack
.model small
.stack 200h

; the constants first: an EQU name must be known before it is used
include constants.inc

; the data segment: variables and tables, then every text
.data
include data.inc
include text.inc

.code

; ------------------------------------------------------------------------------
; main  -  program entry point
;   Purpose : prepare everything, then show the main menu again and again
;             until the player chooses [6] Exit
;   Input   : none
;   Output  : none (ends the program)
;   Calls   : InitScreen, BuildLooks, InstallGameInt, SeedRandom, LoadScores, SelectPlayer,
;             MainMenu, NewGameSetup, DuelSetup, PlaySession, ShowLeaderboard,
;             CycleDifficulty, ShowHelp, RemoveGameInt
; ------------------------------------------------------------------------------
main proc
    ; ---- 1. segment registers ----
    mov ax, @data           ; DS cannot be loaded with a number directly,
    mov ds, ax              ; so the data segment address goes through AX
    mov es, ax              ; ES = DS too, for string instructions (MOVSB)
    cld                     ; direction flag = 0: string instructions go forward

    ; ---- 2. start-up ----
    call InitScreen         ; 80x25 colour text mode, hidden cursor, VGA pictures
    call BuildLooks         ; the picture of every road and building cell
    call InstallGameInt     ; our own interrupt 60h draws the characters
    call SeedRandom         ; random numbers start from the BIOS clock
    call LoadScores         ; hall of fame from RHSCORES.DAT

    ; ---- 3. main menu: one pass of the loop per choice ----
mm_loop:
    mov al, 0               ; menus always work with player 1
    call SelectPlayer       ; (after a duel, player 2 may still be active)
    call MainMenu           ; AL = key pressed
    cmp al, '1'             ; [1] single player
    jne mm_not1             ; not this key: test the next one
    mov numPlayers, 1
    call NewGameSetup       ; name, cab and game mode
    call PlaySession        ; play until the player wants the menu again
    jmp mm_loop             ; back to the main menu
mm_not1:
    cmp al, '2'             ; [2] two-player duel
    jne mm_not2
    mov numPlayers, 2
    call DuelSetup          ; the names of both players
    call PlaySession        ; play until the players want the menu again
    jmp mm_loop
mm_not2:
    cmp al, '3'             ; [3] hall of fame
    jne mm_not3
    call ShowLeaderboard    ; the top 10, back after any key
    jmp mm_loop
mm_not3:
    cmp al, '4'             ; [4] change the difficulty
    jne mm_not4
    call CycleDifficulty    ; easy -> medium -> hard -> easy
    jmp mm_loop             ; the menu shows the new difficulty
mm_not4:
    cmp al, '5'             ; [5] how to play
    jne mm_not5
    call ShowHelp           ; the help screen, back after any key
    jmp mm_loop
mm_not5:
    cmp al, '6'             ; [6] exit - only [6] quits, a stray ESC does nothing
    je mm_exit
    jmp mm_loop             ; any other key: show the menu again

    ; ---- 4. leave the program cleanly ----
mm_exit:
    call RemoveGameInt      ; give INT 60h back before we leave memory
    mov ax, 0003h           ; leave a clean text screen behind
    int 10h                 ; (setting the mode again also clears the screen)
    mov ax, 4C00h           ; DOS function 4Ch: end the program, return code 0
    int 21h                 ; back to DOS - this call does not return
main endp

; all procedures, one module (file) after the other
include screen.inc
include vectors.inc
include menus.inc
include session.inc
include gameloop.inc
include logic.inc
include world.inc
include players.inc
include render.inc
include hud.inc
include scores.inc
include utils.inc

; end of the source; the program starts at main
end main
