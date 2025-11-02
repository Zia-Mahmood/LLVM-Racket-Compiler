(let ([x (read)]) (let ([y (read)]) (if (or (and (< x 0) (> y 0)) (and (> x 0) (< y 0))) (- y x) (+ y x))))
