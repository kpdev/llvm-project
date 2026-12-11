#include "pp-linked-triangle.h"
#include <stdio.h>

void printTriangle()
{
    struct Figure.Triangle ft;
    ft.@a = 1;
    ft.@b = 2;
    ft.@c = 3;
    ft.color = 0x00000001;

    printf("FigTriangle: %d %d %d %u\n", ft.@a, ft.@b, ft.@c, ft.color);
    printf("Triangle tags check: [%d]\n",
        (int)(ft.__pp_specialization_type == 3));
}

__attribute__((visibility("hidden")))
void PrintFigure<struct Figure.Triangle *p>() {
    struct Figure.Triangle t = *p;
    printf(">>> Triangle: color = %d, a = %d, b = %d, c = %d\n",
            t.color, t.@a, t.@b, t.@c);
}
