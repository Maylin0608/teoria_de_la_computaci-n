    decl int a
    a := 5
    decl int b
    b := 9
    decl bool p
    decl bool q
    t1 := a < b
    p := t1
    printb p
    t2 := a >= b
    q := t2
    printb q
    ifFalse p goto L1
    ifFalse q goto L1
    t3 := true
    goto L2
L1:
    t3 := false
L2:
    printb t3
    if p goto L5
    ifFalse q goto L3
L5:
    t4 := true
    goto L4
L3:
    t4 := false
L4:
    printb t4
    t5 := ! q
    printb t5
    ifFalse a == 5 goto L6
    ifFalse b != 5 goto L6
    t6 := true
    goto L7
L6:
    t6 := false
L7:
    printb t6
    ifFalse a < b goto L10
    ifFalse b == 9 goto L8
    ifFalse a > 6 goto L8
L10:
    t7 := true
    goto L9
L8:
    t7 := false
L9:
    printb t7
    t8 := p == q
    printb t8
    t9 := true != false
    printb t9
    halt
