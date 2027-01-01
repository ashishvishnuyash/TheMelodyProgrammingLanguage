#include <stdio.h>
extern long long mdy_reading_seconds(long long);
extern double mdy_scale(double, double);
int main(void) {
    long long seconds = mdy_reading_seconds(201);
    double value = mdy_scale(1.5, 3.0);
    printf("%lld %g\n", seconds, value);
    return seconds != 61 || value != 4.5;
}
