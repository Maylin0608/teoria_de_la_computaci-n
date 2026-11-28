    decl int d
    d := 0
    decl int n
    n := 10
    ifFalse d != 0 goto L1
    t1 := n / d
    ifFalse t1 > 1 goto L1
    print 1
    goto L2
L1:
    print 0
L2:
    if d == 0 goto L5
    t2 := n / d
    ifFalse t2 > 1 goto L3
L5:
    print 2
    goto L4
L3:
    print 3
L4:
    decl bool safe
    ifFalse d != 0 goto L6
    t4 := n / d
    ifFalse t4 > 1 goto L6
    t3 := true
    goto L7
L6:
    t3 := false
L7:
    safe := t3
    printb safe
L8:
    ifFalse d < 3 goto L9
    if d == 2 goto L9
    t5 := d + 1
    d := t5
    goto L8
L9:
    print d
    halt
