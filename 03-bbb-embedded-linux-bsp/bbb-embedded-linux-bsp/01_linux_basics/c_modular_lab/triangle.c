#include <math.h>
#include <stdio.h>
#include "circle.h"
#include "triangle.h"

#ifndef DEBUG
#define DEBUG 0
#endif

float triangleCircumference(float length1, float length2, float angle)
{
    double rad = (double)angle * PI / 180.0;
    double length3 = sqrt((double)length1 * length1 +
                          (double)length2 * length2 -
                          2.0 * length1 * length2 * cos(rad));

#if DEBUG
    printf("[DEBUG] rad = %f, length3 = %f\n", rad, length3);
#endif

    return (float)(length1 + length2 + length3);
}

float triangleArea(float length1, float length2, float angle)
{
    double rad = (double)angle * PI / 180.0;
    double area = 0.5 * (double)length1 * (double)length2 * sin(rad);

#if DEBUG
    printf("[DEBUG] rad = %f, area = %f\n", rad, area);
#endif

    return (float)area;
}
