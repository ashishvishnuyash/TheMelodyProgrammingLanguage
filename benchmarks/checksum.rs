// Optional comparison only. Use the same input and output as the C baseline.
#![no_std]

#[no_mangle]
pub extern "C" fn checksum(n: i64) -> i64 {
    let mut state = 17_i64;
    for i in 0..n {
        state = (state * 48271 + i) % 2147483647;
    }
    state
}
