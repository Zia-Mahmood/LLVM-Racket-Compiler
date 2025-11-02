(let ([x #f])
  (if (and #f (begin (set! x #t) x)) 0 10))
