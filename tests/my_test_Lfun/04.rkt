(define (double [x : Integer]) : Integer
  (+ x x))
(define (inc [x : Integer]) : Integer
  (+ x 1))
(double (inc 3))
