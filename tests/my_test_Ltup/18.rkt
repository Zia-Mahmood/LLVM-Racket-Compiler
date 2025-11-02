(let ([v (vector 0 0 0 0)]) (let ([i 0]) (begin (while (< i 3) (begin (vector-set! v 1 (+ i 1)) (set! i (+ i 1)) ) ) v)))  
