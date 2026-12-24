; Lets Panos 1.40 use times from 2000 to 2099.
; year2000.py puts this in place of parts of TimeAndDate, module 7 of the program. Each part says
; which addresses it replaces. What is left over is filled with NOPs, so nothing else moves.
;
; EXT(n) is an entry in the module's table of procedures in other places:
;    2  is a time valid?                    8  read two digits
;    5  make an error                       9  time to time stamp
;    7  length of a string                 11  copy a string        12  write two digits

FIRST_YEAR_OF_1900S:    .equ 80         ; a year with two digits: 80 to 99 are 19xx, 00 to 79 are 20xx
LAST_YEAR:              .equ 199        ; 2099, counted from 1900. 2100 won't be a leap year

; ---- Write the last two digits of a number. It used to write all of a number under 100.
; REPLACES 00BE0 00C1E
        .org 0xBE0
put_two:
        ENTER   [], 0
        MOVD    24(FP), R0
        MOVQD   0, R1
        DEID    100, R0                 ; leaves the remainder in R0
        MOVQD   0, R1
        DEID    10, R0                  ; the tens in R1, and the rest in R0
        ADDD    '0', R0
        ADDD    '0', R1
        MOVD    20(FP), R2
        MOVB    R1, 0(12(FP))[R2:B]
        ADDQD   1, R2
        MOVB    R0, 0(12(FP))[R2:B]
        EXIT    []
        RXP     16

; ---- Is a time valid? R7 is its address. The code after this refuses years before 1910, and
; ---- needs the year in R2. It also checks R5, which used to be the year without its century.
; REPLACES 00C7B 00CA6
        .org 0xC7B
        MOVD    0(R7), R2
        MOVQD   0, R5
        CMPD    R2, LAST_YEAR
        BHI     not_valid

        .org 0xD39                      ; what is here doesn't change
not_valid:

; ---- Read a standard time, such as 1985-02-17 11:23:12.14. The century can now be 20.
; REPLACES 01036 01148
        .org 0x1036
read_standard:
        ENTER   [R5, R6, R7], 32        ; the time is at -28(FP), and the century at -32(FP)
        MOVD    16(FP), R7
        MOVD    20(FP), TOS
        MOVD    R7, TOS
        CXP     EXT(7)
        CMPD    R0, 22
        BLO     not_a_time

        ADDR    -32(FP), TOS
        MOVQD   0, TOS
        MOVD    20(FP), TOS
        MOVD    R7, TOS
        CXP     EXT(8)
        CMPQD   0, R0
        BEQ     not_a_time

        ADDR    -28(FP), R6
        MOVQD   2, R5                   ; the year is at 2, and each of the others 3 further on
next_number:
        MOVD    R6, TOS
        MOVD    R5, TOS
        MOVD    20(FP), TOS
        MOVD    R7, TOS
        CXP     EXT(8)
        CMPQD   0, R0
        BEQ     not_a_time
        ADDQD   4, R6
        ADDQD   3, R5
        CMPD    R5, 20
        BLS     next_number

        MOVD    -32(FP), R0
        SUBD    19, R0
        CMPQD   1, R0                   ; unsigned, so a century before 19 fails too
        BLO     not_a_time
        MULD    100, R0
        ADDD    R0, -28(FP)
        ADDR    -28(FP), TOS
        CXP     EXT(2)
        CMPQD   0, R0
        BEQ     not_a_time
        MOVD    12(FP), TOS
        ADDR    -28(FP), TOS
        CXP     EXT(9)
        MOVQD   0, R0
        BR      done
not_a_time:
        MOVQD   2, TOS
        CXP     EXT(5)
done:
        EXIT    [R5, R6, R7]
        RXP     12

; Finds the century of a year that has two digits, and then checks the time. R7 is its address.
; Returns R0, which is 0 if it isn't valid.
check_two_digits:
        CMPD    0(R7), FIRST_YEAR_OF_1900S
        BHS     has_century
        ADDD    100, 0(R7)
has_century:
        MOVD    R7, TOS
        CXP     EXT(2)
        RET     0
        NOP

; ---- Read a textual time, such as 16 May 84 20:54:19.
; REPLACES 01262 01266
        .org 0x1262
        BSR     check_two_digits
        NOP

; ---- Write a standard time.
; REPLACES 01289 01308
        .org 0x1289
write_standard:
        ENTER   [R6, R7], 0
        MOVD    16(FP), TOS
        MOVD    12(FP), TOS
        MOVZBD  22, TOS
        ADDR    38(4(SB)), TOS          ; 1985-02-17 11:23:12.14
        CXP     EXT(11)
        MOVD    20(FP), R7
        CMPD    0(R7), 100
        BLO     write_numbers
        MOVW    0x3032, 0(12(FP))       ; the characters 2 and 0
write_numbers:
        MOVQD   2, R6
write_next:
        MOVD    0(R7), TOS
        MOVD    R6, TOS
        MOVD    16(FP), TOS
        MOVD    12(FP), TOS
        CXP     EXT(12)
        ADDQD   4, R7
        ADDQD   3, R6
        CMPD    R6, 20
        BLS     write_next
        EXIT    [R6, R7]
        RXP     12

; ---- Make a time stamp from numbers. The clock of a Master gives a year with two digits.
; REPLACES 016C2 016C6
        .org 0x16C2
        BSR     check_two_digits
        NOP
