; ==============================================================================
;  players.inc  -  Two players: switching the active player
;  Part of RUSH HOUR - CITY TAXI  (main file: RUSHHOUR.asm)
; ==============================================================================
;
;  WHAT THIS FILE DOES
;    Lets the same game code work for two players. Everything about one cab
;    is a 32-byte block (see data.inc). The game code always works on the
;    ACTIVE block (taxiX .. playerName). In a duel the other player's block
;    waits in p1Save or p2Save.
;
;  KEY IDEAS
;    * Switching players = copy the active block out to its save slot and
;      copy the other block in, with REP MOVSB (copies CX bytes from DS:SI
;      to ES:DI).
;    * The waiting player is read straight from its save slot with
;      base + displacement addressing: [si+PO_X], [si+PO_Y] ...
;    * NearOther returns its answer in the CARRY FLAG (STC = set, CLC =
;      clear), so the caller can simply use JC / JNC.
;
;  PROCEDURES
;    SelectPlayer  makes player AL (0 or 1) the active player
;    SlotOf        AL = player  ->  DI = address of that player's save slot
;    OtherSlot     SI = save slot of the player that is NOT active (duel)
;    NearOther     duel: CF = 1 if cell BL,BH is near the other cab or its target
; ==============================================================================

; ------------------------------------------------------------------------------
; SelectPlayer
;   Purpose : make player AL the active player
;   Input   : AL = player (0 = player 1, 1 = player 2)
;   Output  : none (all registers kept). curPlayer = AL.
;   Calls   : SlotOf
;   Steps   : 1. already active? then there is nothing to do
;             2. copy the active block (32 bytes) into its own save slot
;             3. copy the new player's save slot into the active block
; ------------------------------------------------------------------------------
SelectPlayer proc
    push ax                 ; save the registers we use
    push cx
    push si
    push di
    cmp al, curPlayer
    je selp_done            ; 1. already active

    ; ---- 2. save the active player into its slot ----
    push ax                 ; keep the new player number
    mov al, curPlayer       ; AL = the player who is active now
    call SlotOf             ; DI = slot of the active player
    mov si, offset taxiX    ; SI = the active block
    mov cx, PL_SIZE         ; CX = 32 bytes
    rep movsb               ; active block -> slot

    ; ---- 3. load the new player from its slot ----
    pop ax                  ; AL = the new player number again
    mov curPlayer, al       ; remember who is active now
    call SlotOf             ; DI = slot of the new player
    mov si, di              ; copy from that slot ...
    mov di, offset taxiX    ; ... into the active block
    mov cx, PL_SIZE         ; CX = 32 bytes
    rep movsb               ; slot -> active block
selp_done:
    pop di                  ; restore in reverse order
    pop si
    pop cx
    pop ax
    ret
SelectPlayer endp

; ------------------------------------------------------------------------------
; SlotOf
;   Purpose : the save slot of a player
;   Input   : AL = player (0 or 1)
;   Output  : DI = offset p1Save or offset p2Save
; ------------------------------------------------------------------------------
SlotOf proc
    mov di, offset p1Save   ; guess player 1 ...
    cmp al, 0
    je slo_done             ; ... right: done
    mov di, offset p2Save   ; else it is player 2
slo_done:
    ret
SlotOf endp

; ------------------------------------------------------------------------------
; OtherSlot
;   Purpose : the save slot of the player that is NOT active (duel)
;   Input   : none
;   Output  : SI = that slot. Its fields are read as [si+PO_X], [si+PO_Y] ...
; ------------------------------------------------------------------------------
OtherSlot proc
    mov si, offset p2Save   ; player 1 active -> the other one is player 2
    cmp curPlayer, 0
    je ots_done
    mov si, offset p1Save   ; player 2 active -> the other one is player 1
ots_done:
    ret
OtherSlot endp

; ------------------------------------------------------------------------------
; NearOther
;   Purpose : duel only: is a cell too close to the other player?
;   Input   : BL = x, BH = y
;   Output  : CF = 1 when the cell is the other player's target or less than
;             SAFE_DIST (3) steps away from the other cab, else CF = 0.
;             In single player always CF = 0.
;   Calls   : OtherSlot
;   Note    : the answer is a FLAG, not a register: STC sets the carry flag,
;             CLC clears it, and the caller jumps with JC / JNC.
; ------------------------------------------------------------------------------
NearOther proc
    push ax                 ; save the registers we use
    push cx
    push si
    cmp numPlayers, 2
    jne nro_clear           ; single player: never near
    call OtherSlot          ; SI = the other player's block

    ; ---- the other player's target? ----
    cmp byte ptr [si+PO_CARRY], 0
    je nro_dist             ; no passenger -> no target
    cmp bl, [si+PO_DSTX]
    jne nro_dist
    cmp bh, [si+PO_DSTY]
    je nro_near             ; exactly the other player's target

    ; ---- close to the other cab?  |x - otherX| + |y - otherY| ----
nro_dist:
    mov al, bl
    sub al, [si+PO_X]       ; AL = x - otherX
    jnc nro_x               ; no borrow: already positive
    neg al                  ; negative: make it positive
nro_x:
    mov cl, bh
    sub cl, [si+PO_Y]       ; CL = y - otherY
    jnc nro_y
    neg cl
nro_y:
    add al, cl              ; AL = distance in steps
    cmp al, SAFE_DIST
    jb nro_near             ; closer than 3 steps
nro_clear:
    clc                     ; CF = 0: not near
    jmp nro_done
nro_near:
    stc                     ; CF = 1: near
nro_done:
    pop si                  ; POP does not change the flags,
    pop cx                  ; so CF survives until RET
    pop ax
    ret
NearOther endp
