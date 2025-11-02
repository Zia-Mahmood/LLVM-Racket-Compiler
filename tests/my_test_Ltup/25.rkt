(let ([a (vector 1 2)])
  (let ([b (vector 2 a)])
    (vector-ref (vector-ref b 1) 0)))  
