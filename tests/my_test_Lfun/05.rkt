(define (map [f : (Integer -> Integer)] [v : Integer])
  : Integer
  (f v))
(define (inc [x : Integer]) : Integer
  (+ x 1))
(map inc 5)
