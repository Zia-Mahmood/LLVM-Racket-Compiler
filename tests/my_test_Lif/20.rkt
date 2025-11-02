(let ([x (read)]) (if (or (and (eq? x 1) (< x 2)) (not (eq? x 3))) (+ x 100) (+ x 200)))
