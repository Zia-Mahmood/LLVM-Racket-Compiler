(let ([v (vector (vector 0) (vector 1))])
  (begin (vector-set! v 0 (vector 9))
  (vector-ref (vector-ref v 0) 0)))  
