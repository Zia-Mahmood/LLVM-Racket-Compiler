(let ([x 1])
  (begin
    (set! x 2)
    (if (and (> x 1) (< x 3))
        (set! x (+ x 5))
        (void)) x)
  )
