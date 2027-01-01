package main

import "fmt"

func main() {
    var n int64
    fmt.Scan(&n)
    state := int64(17)
    for i := int64(0); i < n; i++ {
        state = (state*48271 + i) % 2147483647
    }
    fmt.Println(state)
}
