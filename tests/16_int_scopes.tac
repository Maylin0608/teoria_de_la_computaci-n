    decl int x
    x := 1
    decl int t1.1
    t1.1 := 100
    decl int x.1
    x.1 := 2
    print x.1
    decl bool x.2
    x.2 := true
    printb x.2
    t1 := x.1 + t1.1
    x.1 := t1
    print x.1
    print x
    decl int i
    i := 0
L1:
    ifFalse i < 3 goto L2
    decl int sq
    t2 := i * i
    sq := t2
    t3 := t1.1 + sq
    t1.1 := t3
    t4 := i + 1
    i := t4
    goto L1
L2:
    print t1.1
    halt
