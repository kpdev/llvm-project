
// RUN: %clang -fno-pic -no-pie -fuse-ld=lld %s -o %t.out && %t.out | FileCheck %s -check-prefix=CHECK-RT

#include <stdio.h>

typedef struct Circle { int r; } Circle;
typedef struct Rectangle { int w, h; } Rectangle;
struct Figure {
    unsigned color;
    int additional_workload;
    double additional_workload2;
    char additional_workload3;
} < struct Circle; struct Rectangle; >;

typedef struct Triangle { int a, b, c; } Triangle;
Figure + < Triangle; >;

struct RectangleCover {
  struct Figure.Circle fc;
  struct Figure.Triangle ft;
  Rectangle r;
} <>;

Figure + < struct RectangleCover; >;

struct RectangleCover g_rc;
struct Figure g_figure;
struct Figure.Circle g_fc;
struct Figure.RectangleCover g_fig_rect;

RectangleCover + < Triangle; >;

struct Figure.RectangleCover.Triangle g_fig_rect_trian;

int main() {
    // CHECK-RT: pf_empty tag = 0
    struct Figure* pf_empty = create_spec(Figure);
    printf("pf_empty tag = %lld\n",
        pf_empty->__pp_specialization_type);

    // CHECK-RT: prc tag = 0
    struct RectangleCover* prc = create_spec(RectangleCover);
    printf("prc tag = %lld\n",
        prc->__pp_specialization_type);

    // CHECK-RT: prc->fc tag = 1
    printf("prc->fc tag = %lld\n",
        prc->fc.__pp_specialization_type);

    // CHECK-RT: prc->ft tag = 3
    printf("prc->ft tag = %lld\n",
        prc->ft.__pp_specialization_type);


    // CHECK-RT: g_rc tag = 0
    printf("g_rc tag = %lld\n",
        g_rc.__pp_specialization_type);

    // CHECK-RT: g_rc.fc tag = 1
    printf("g_rc.fc tag = %lld\n",
        g_rc.fc.__pp_specialization_type);

    // CHECK-RT: g_rc.ft tag = 3
    printf("g_rc.ft tag = %lld\n",
        g_rc.ft.__pp_specialization_type);

    // Just check compilation
    init_spec(Figure.Rectangle, &(g_rc.fc));
    // CHECK-RT: g_rc.fc tag = 2
    printf("g_rc.fc tag = %lld\n",
        g_rc.fc.__pp_specialization_type);

    // CHECK-RT: g_figure tag = 0
    printf("g_figure tag = %lld\n",
        g_figure.__pp_specialization_type);

    // CHECK-RT: g_fc tag = 1
    printf("g_fc tag = %lld\n",
        g_fc.__pp_specialization_type);

    // CHECK-RT: g_fig_rect tag = 4
    printf("g_fig_rect tag = %lld\n",
        g_fig_rect.__pp_specialization_type);

    // CHECK-RT: g_fig_rect_trian.@ tag = 1
    printf("g_fig_rect_trian.@ tag = %lld\n",
        g_fig_rect_trian.@.__pp_specialization_type);

    // CHECK-RT: g_fig_rect_trian.@.fc tag = 1
    printf("g_fig_rect_trian.@.fc tag = %lld\n",
        g_fig_rect_trian.@.fc.__pp_specialization_type);

    // PP-EXT TODO: Make it work
    // C~HECK-RT: g_fig_rect_trian.@.ft tag = 3
    printf("g_fig_rect_trian.@.ft tag = %lld\n",
        g_fig_rect_trian.@.ft.__pp_specialization_type);

    struct RectangleCover rc;
    // CHECK-RT: rc tag = 0
    printf("rc tag = %lld\n",
        rc.__pp_specialization_type);

    // CHECK-RT: rc.fc tag = 1
    printf("rc.fc tag = %lld\n",
        rc.fc.__pp_specialization_type);

    // CHECK-RT: rc.ft tag = 3
    printf("rc.ft tag = %lld\n",
        rc.ft.__pp_specialization_type);
    return 0;
}
