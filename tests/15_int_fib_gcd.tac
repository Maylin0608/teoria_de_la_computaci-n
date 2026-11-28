    decl int a
    a := 0
    decl int b
    b := 1
    decl int i
    i := 0
    decl int tmp
L1:
    ifFalse i < 12 goto L2
    print a
    t1 := a + b
    tmp := t1
    a := b
    b := tmp
    t2 := i + 1
    i := t2
    goto L1
L2:
    decl int x
    x := 1071
    decl int y
    y := 462
L3:
    ifFalse y != 0 goto L4
    t3 := x % y
    tmp := t3
    x := y
    y := tmp
    goto L3
L4:
    print x
    decl int c
    c := 27
    decl int steps
    steps := 0
L5:
    ifFalse c != 1 goto L6
    t4 := c % 2
    ifFalse t4 == 0 goto L7
    t5 := c / 2
    c := t5
    goto L8
L7:
    t6 := 3 * c
    t7 := t6 + 1
    c := t7
L8:
    t8 := steps + 1
    steps := t8
    goto L5
L6:
    print steps
    decl int year
    year := 2024
    decl bool leap
    t10 := year % 4
    ifFalse t10 == 0 goto L12
    t11 := year % 100
    if t11 != 0 goto L11
L12:
    t12 := year % 400
    ifFalse t12 == 0 goto L9
L11:
    t9 := true
    goto L10
L9:
    t9 := false
L10:
    leap := t9
    printb leap
    halt
