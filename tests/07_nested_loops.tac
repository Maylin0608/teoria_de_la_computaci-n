    decl int i
    i := 1
    decl int j
    decl int pairs
    pairs := 0
L1:
    ifFalse i <= 4 goto L2
    j := 1
L3:
    ifFalse j <= 4 goto L4
    ifFalse i < j goto L5
    t1 := pairs + 1
    pairs := t1
L5:
    ifFalse i == j goto L6
    t2 := i * j
    print t2
L6:
    t3 := j + 1
    j := t3
    goto L3
L4:
    t4 := i + 1
    i := t4
    goto L1
L2:
    print pairs
    halt
