(let ([v (vector 1 2 3)])
  (begin
    (vector-set! v 0 (vector-length v))
    (vector-set! v 2 (vector-ref v 0))
    v))  
