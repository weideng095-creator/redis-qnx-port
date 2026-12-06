#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <float.h>
int main(void) {
    printf("sizeof(long double)=%zu sizeof(double)=%zu\n", sizeof(long double), sizeof(double));
    long double a = strtold("17179869184", NULL);
    long double b = strtold("1.5", NULL);
    printf("strtold sum: %.17Lf\n", a + b);
    printf("literal sum: %.17Lf\n", 17179869184.0L + 1.5L);
    const char *dblmax = "179769313486231570814527423731704356798070567525844996598917476803157260780028538760589558632766878171540458953514382464234321326889464182768467546703537516986049910576551282076245490090389328944075868508455133942304583236903222948165808559332123348274797826204144723168738177180919299881250404026184124858368.00000000000000000";
    long double m = strtold(dblmax, NULL);
    printf("strtold(DBL_MAX decimal): isinf=%d value=%.17Lg\n", isinf(m) ? 1 : 0, m);
    double dm = strtod(dblmax, NULL);
    printf("strtod(DBL_MAX decimal): isinf=%d value=%.17g\n", isinf(dm) ? 1 : 0, dm);
    double d = strtod("0.94252572625061759", NULL);
    printf("strtod(0.94252572625061759): %.17g\n", d);
    double e = strtod("17179869185.5", NULL);
    printf("strtod(17179869185.5): %.17g\n", e);
    return 0;
}
