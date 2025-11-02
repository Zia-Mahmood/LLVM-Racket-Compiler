(let ([v (vector (vector) (vector 7 3))])
  (if (eq? (vector-length (vector-ref v 0)) 0)
      (vector-ref (vector-ref v 1) 0)
      (vector-ref (vector-ref v 1) 1)))  