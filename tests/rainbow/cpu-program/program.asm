; Original native-mode diagnostic, assembled by make_program.py.
; Program fetches in bank $00, test words in bank $02 shared DRAM.
; Fixture enters at $00:E000 (reset/vector entry is outside this test).
        .org $E000
        CLC
        XCE
        REP #$30
loop:   LDA #$1234
        STA $020000
        LDA $020000
        EOR #$A55A
        STA $020002
        LDA $020002
        CMP #$B76E
        BNE fail
        BRA loop
fail:   STP
