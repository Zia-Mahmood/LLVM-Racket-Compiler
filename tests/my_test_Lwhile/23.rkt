(let ([x #f])
  (if (or #t (begin (set! x #t) x)) 0 10))
