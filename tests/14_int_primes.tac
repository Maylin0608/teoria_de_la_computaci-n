    decl int n
    n := 2
    decl int count
    count := 0
L1:
    ifFalse n < 50 goto L2
    decl int d
    d := 2
    decl bool prime
    prime := true
L3:
    t1 := d * d
    ifFalse t1 <= n goto L4
    ifFalse prime goto L4
    t2 := n % d
    ifFalse t2 == 0 goto L5
    prime := false
L5:
    t3 := d + 1
    d := t3
    goto L3
L4:
    ifFalse prime goto L6
    print n
    t4 := count + 1
    count := t4
L6:
    t5 := n + 1
    n := t5
    goto L1
L2:
    print count
    halt
