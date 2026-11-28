    decl int x
    x := 3
    decl int y
    y := 8
    decl int z
    ifFalse x < y goto L1
    z := 1
    goto L2
L1:
    z := 0
L2:
    print z
    ifFalse x > y goto L3
    print 100
    goto L4
L3:
    print 200
L4:
    ifFalse x == 3 goto L5
    print 300
L5:
    ifFalse y < 0 goto L6
    t1 := - 1
    print t1
    goto L7
L6:
    ifFalse y < 5 goto L8
    print 5
    goto L9
L8:
    ifFalse y < 10 goto L10
    print 10
    goto L11
L10:
    print 99
L11:
L9:
L7:
    halt
