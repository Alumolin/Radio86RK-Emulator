; Intel 8080 / KR580VM80A. Monitor 32K.
        ORG 1000H
        MVI C,41H       ; letter A
        CALL 0F809H     ; ROM console output, argument in C
        JMP 0F86CH      ; return to the 32K Monitor command prompt
        END
