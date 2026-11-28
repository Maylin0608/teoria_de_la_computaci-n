    decl int x
    decl int sum
    decl bool ok
    x := 1
    sum := 0
L1:
    ifFalse x <= 3 goto L2
    t1 := sum + x
    sum := t1
    t2 := x + 1
    x := t2
    goto L1
L2:
    t3 := sum == 6
    ok := t3
    ifFalse ok goto L3
    print sum
    goto L4
L3:
    print 0
L4:
    halt
