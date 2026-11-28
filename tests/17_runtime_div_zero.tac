    decl int n
    n := 3
    decl int total
    total := 60
L1:
    ifFalse n >= 0 goto L2
    t1 := total / n
    print t1
    t2 := n - 1
    n := t2
    goto L1
L2:
    halt
