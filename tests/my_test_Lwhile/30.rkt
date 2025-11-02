(let ([i 0])
  (begin (while (< i 2)
    (if (eq? i 1) (set! i 5) (set! i (+ i 1)) ))
  i))
