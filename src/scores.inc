; ==============================================================================
;  scores.inc  -  Hall of fame: sorted top 10, saved in RHSCORES.DAT
;  Part of RUSH HOUR - CITY TAXI  (main file: RUSHHOUR.asm)
; ==============================================================================
;
;  WHAT THIS FILE DOES
;    Keeps the 10 best scores in order (best first) and saves them in the
;    file RHSCORES.DAT, so they are still there the next time the game runs.
;
;  KEY IDEAS
;    * Sorted insert (like one step of insertion sort): find the first
;      entry with a lower score, move every entry from there one place
;      down, write the new one into the gap. The 10th entry falls off.
;    * Two parallel arrays: lbNames (12 bytes per name) and lbScores
;      (1 word per score). Entry i: name at lbNames + i * 12,
;      score at lbScores + i * 2.
;    * lbCount, lbNames and lbScores lie one after the other in memory
;      (141 bytes), so ONE DOS call reads or writes the whole table.
;    * DOS file functions (INT 21h), CF = 1 means an error:
;        3Ch create   3Dh open   3Fh read   40h write   3Eh close
;      Open / create return a file HANDLE in AX; read, write and close
;      need that handle in BX.
;
;  PROCEDURES
;    RecordScore  puts a good score into the hall of fame and saves the file
;    InsertScore  puts (playerName, score) into the sorted top-10 table
;    LoadScores   reads RHSCORES.DAT (if it exists) into lbCount/lbNames/lbScores
;    SaveScores   writes the hall of fame to RHSCORES.DAT
; ==============================================================================

; ------------------------------------------------------------------------------
; RecordScore
;   Purpose : after a game, put the active player's score into the hall of
;             fame if it is good enough, and save the file
;   Input   : none (reads score, trips, playerName)
;   Output  : none. newRank = 1..10, or 0 when it did not get in.
;   Calls   : InsertScore, SaveScores
;   Rules   : only a game with at least one trip and a score above 0 counts
; ------------------------------------------------------------------------------
RecordScore proc
    mov newRank, 0          ; not ranked yet
    cmp trips, 0
    je rec_done             ; no trip: does not count
    cmp score, 0
    jle rec_done            ; score 0 or below: does not count
    call InsertScore        ; try to put it into the table
    cmp newRank, 0
    je rec_done             ; not good enough: nothing to save
    call SaveScores         ; the table changed: write the file
rec_done:
    ret
RecordScore endp

; ------------------------------------------------------------------------------
; InsertScore
;   Purpose : put (playerName, score) into the sorted top-10 table
;   Input   : none (reads playerName and score)
;   Output  : none (all registers kept). newRank = 1..10, or 0 when the
;             score was not good enough.
;   Steps   : 1. BX = first position whose score is lower than ours
;                (at the end of the list: only if there is room left)
;             2. one more entry, unless the table is already full
;             3. move entries BX .. last one place down (from the bottom up,
;                so nothing is overwritten before it is copied)
;             4. write the new name and score at position BX
;   Example : scores 90, 70, 40 and a new 80  ->  BX = 1 (80 > 70)
;             40 moves to slot 3, 70 moves to slot 2, 80 goes into slot 1
;             -> 90, 80, 70, 40   and newRank = 2
; ------------------------------------------------------------------------------
InsertScore proc
    push ax                 ; save the registers we use
    push bx
    push cx
    push dx
    push si
    push di
    mov newRank, 0          ; not ranked yet
    mov ax, score           ; AX = the new score

    ; ---- 1. find the position ----
    xor bx, bx              ; BX = position we are checking
is_find:
    mov cl, lbCount         ; CX = entries in the table
    mov ch, 0
    cmp bx, cx
    jae is_atEnd            ; past the last entry
    mov si, bx
    shl si, 1               ; SI = BX * 2 (scores are words)
    cmp ax, lbScores[si]
    jg is_found             ; better than this entry -> goes here (signed)
    inc bx                  ; not better: look at the next entry
    jmp is_find
is_atEnd:
    cmp bx, LB_MAX          ; not better than anybody: only if there is room
    jae is_done

    ; ---- 2. one more entry (when the table is full, the last falls off) ----
is_found:
    mov cl, lbCount         ; CX = entries in the table
    mov ch, 0
    cmp cx, LB_MAX
    jae is_shift            ; table full: count stays 10
    inc lbCount             ; one entry more
    inc cx

    ; ---- 3. move entries down: entry[j] = entry[j-1], j from last to BX+1 ----
is_shift:
    mov dx, cx              ; DX = j = last used slot
    dec dx
is_move:
    cmp dx, bx
    jbe is_put              ; reached our position: the gap is ready
    mov si, dx              ; score[j] = score[j-1]
    shl si, 1               ; SI = j * 2 (word array)
    push ax                 ; keep the new score
    mov ax, lbScores[si-2]  ; AX = score[j-1]
    mov lbScores[si], ax    ; -> score[j]
    pop ax                  ; the new score again
    push ax                 ; name[j] = name[j-1]  (12 bytes with REP MOVSB)
    push cx
    mov ax, dx              ; AX = j
    mov cl, NAME_LEN
    mul cl                  ; AX = j * 12
    mov di, offset lbNames
    add di, ax              ; DI = name[j]
    mov si, di
    sub si, NAME_LEN        ; SI = name[j-1]
    mov cx, NAME_LEN        ; CX = 12 bytes
    rep movsb               ; copy the name one slot down
    pop cx
    pop ax
    dec dx                  ; j - 1: the next entry up
    jmp is_move

    ; ---- 4. the new entry at position BX ----
is_put:
    mov si, bx
    shl si, 1               ; SI = BX * 2
    mov lbScores[si], ax    ; score[BX] = new score
    mov ax, bx              ; AX = BX
    mov cl, NAME_LEN
    mul cl                  ; AX = BX * 12
    mov di, offset lbNames
    add di, ax              ; DI = name[BX]
    mov si, offset playerName
    mov cx, NAME_LEN
    rep movsb               ; copy the player's name there
    inc bx                  ; position 0 is rank 1 ...
    mov newRank, bl         ; rank = position + 1
is_done:
    pop di                  ; restore in reverse order
    pop si
    pop dx
    pop cx
    pop bx
    pop ax
    ret
InsertScore endp

; ------------------------------------------------------------------------------
; LoadScores
;   Purpose : read the hall of fame from RHSCORES.DAT (if the file exists)
;   Input   : none
;   Output  : none (all registers kept). lbCount, lbNames, lbScores filled;
;             no file or a broken file -> an empty table (lbCount = 0).
; ------------------------------------------------------------------------------
LoadScores proc
    push ax                 ; save the registers we use
    push bx
    push cx
    push dx
    mov lbCount, 0          ; start with an empty table
    mov ah, 3Dh             ; DOS: open file,
    mov al, 0               ;   AL = 0: for reading only
    mov dx, offset scoreFile ;  DS:DX = file name (0-terminated)
    int 21h
    jc ls_done              ; CF = 1: no file yet -> empty table
    mov bx, ax              ; BX = file handle
    mov ah, 3Fh             ; DOS: read from file,
    mov cx, LB_BYTES        ;   CX = 141 bytes (the whole table)
    mov dx, offset lbCount  ;   DS:DX = where they go
    int 21h
    jc ls_bad               ; read error
    cmp ax, LB_BYTES        ; AX = bytes really read
    jne ls_bad              ; file too short
    cmp lbCount, LB_MAX
    jbe ls_close            ; count 0..10: the file is fine
ls_bad:
    mov lbCount, 0          ; broken file: start with an empty table
ls_close:
    mov ah, 3Eh             ; DOS: close file (BX = handle)
    int 21h
ls_done:
    pop dx                  ; restore in reverse order
    pop cx
    pop bx
    pop ax
    ret
LoadScores endp

; ------------------------------------------------------------------------------
; SaveScores
;   Purpose : write the hall of fame to RHSCORES.DAT
;   Input   : none
;   Output  : none (all registers kept)
; ------------------------------------------------------------------------------
SaveScores proc
    push ax                 ; save the registers we use
    push bx
    push cx
    push dx
    mov ah, 3Ch             ; DOS: create file (an old one is overwritten),
    mov cx, 0               ;   CX = 0: normal file attributes
    mov dx, offset scoreFile ;  DS:DX = file name
    int 21h
    jc svs_done             ; could not create it: give up quietly
    mov bx, ax              ; BX = file handle
    mov ah, 40h             ; DOS: write to file,
    mov cx, LB_BYTES        ;   CX = 141 bytes (the whole table)
    mov dx, offset lbCount  ;   DS:DX = from here
    int 21h
    mov ah, 3Eh             ; DOS: close file (BX = handle)
    int 21h
svs_done:
    pop dx                  ; restore in reverse order
    pop cx
    pop bx
    pop ax
    ret
SaveScores endp
