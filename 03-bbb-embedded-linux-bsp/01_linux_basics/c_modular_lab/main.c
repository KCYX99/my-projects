#include <stdio.h>
#include "circle.h"
#include "triangle.h"

#define DEBUG 0
#define R 5
#define LENGTH_A 5
#define LENGTH_B 12
#define ANGLE 90

int main(void)
{
#if DEBUG
    printf("[DEBUG] R=%d, LENGTH_A=%d, LENGTH_B=%d, ANGLE=%d\n",
           R, LENGTH_A, LENGTH_B, ANGLE);
#endif

    printf("Circle (r = %d):\n", R);
    printf("  Circumference = %.4f\n", circleCircumference((float)R));
    printf("  Area          = %.4f\n", circleArea((float)R));

    printf("Triangle (a = %d, b = %d, angle = %d deg):\n",
           LENGTH_A, LENGTH_B, ANGLE);
    printf("  Circumference = %.4f\n",
           triangleCircumference((float)LENGTH_A, (float)LENGTH_B, (float)ANGLE));
    printf("  Area          = %.4f\n",
           triangleArea((float)LENGTH_A, (float)LENGTH_B, (float)ANGLE));

    return 0;
}
