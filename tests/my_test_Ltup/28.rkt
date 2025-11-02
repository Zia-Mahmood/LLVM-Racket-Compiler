(let ([v (vector 1)]) (let ([i 0]) (begin (while (< i 3) (begin (vector-set! v 0 (+ (vector-ref v 0) 2)) (set! i (+ i 1)) ) ) (vector-ref v 0))))  
