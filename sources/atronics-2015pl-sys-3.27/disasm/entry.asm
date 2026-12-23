; 2015PL.SYS v3.27 - device header, strategy and interrupt entry
; Hand-decoded from the binary. Offsets are file offsets = CS offsets
; (a .SYS file loads at offset 0 of its segment).
; Assembler syntax: NASM. CPU: 286+ (uses PUSHA).

        cpu     386
        bits    16
        org     0

; ---------------------------------------------------------------------------
; 0000  DOS device driver header
; ---------------------------------------------------------------------------
dev_header:
        dd      0FFFFFFFFh              ; 0000 next driver (filled by DOS)
        dw      68C2h                   ; 0004 attribute: BLOCK device,
                                        ;   b14 IOCTL r/w, b13 non-IBM fmt,
                                        ;   b11 open/close/removable,
                                        ;   b7 IOCTL query, b6 generic IOCTL +
                                        ;   get/set logical drive,
                                        ;   b1 32-bit sector addressing
        dw      strategy                ; 0006 -> 0AC7h
        dw      interrupt               ; 0008 -> 0AD2h
        db      'ATI-DC50'              ; 000A unit count byte (overwritten
                                        ;   by DOS) + signature; the driver
                                        ;   searches memory for this string
                                        ;   to detect a prior copy.

; 0012  req_hdr_ptr   dd  ?             ; far ptr to DOS request header
; 0014  (segment half of the above)
; 04CC  local stack top
; 04CD  saved_sp      dw  ?
; 04CF  saved_ss      dw  ?
; 078B  unit_to_drive db  ?[]           ; DOS sub-unit -> physical drive map
; 0AC1  cur_drive     db  ?             ; physical drive for current request

; ---------------------------------------------------------------------------
; 0AC7  strategy: save ES:BX request header pointer
; ---------------------------------------------------------------------------
strategy:                               ; 0AC7
        mov     [cs:0014h], es          ; 2E 8C 06 14 00
        mov     [cs:0012h], bx          ; 2E 89 1E 12 00
        retf                            ; CB

; ---------------------------------------------------------------------------
; 0AD2  interrupt: switch to private stack, map unit -> drive, dispatch
; ---------------------------------------------------------------------------
interrupt:                              ; 0AD2
        cld
        push    es
        push    ds
        pushf
        pusha
        mov     ax, cs
        mov     ds, ax
        cli
        mov     [04CDh], sp             ; save caller stack
        mov     [04CFh], ss
        mov     sp, 04CCh               ; private stack in driver segment
        mov     ss, ax
        sti
        les     bx, [0012h]             ; ES:BX = request header
        push    bx
        xor     ax, ax
        mov     al, [es:bx+1]           ; rh.unit (sub-unit number)
        mov     bx, ax
        mov     al, [cs:bx+078Bh]       ; unit_to_drive[unit]
        mov     [cs:0AC1h], al          ; cur_drive
        ; ... continues at 0AFFh (command dispatch, not yet decoded)
