(let ([x 2]) (begin
  (set! x 1)
  (set! x (+ x 1))
  (vector-length (vector x x x)))  )
