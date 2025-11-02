(let ([v (vector 1 2 3)])
  (if (> (vector-length v) 2)
      (vector-ref v 2)
      (vector-ref v 1)))  
