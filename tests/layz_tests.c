#include "unity.h"
#include "unity_internals.h"

#define LAYZ_IMPLEMENTATION
#include "layz.h"

void setUp(void) {}
void tearDown(void) {}

// layz.h: sizing (fit, grow, fixed, percent, limits, shrinking), measured
// content, alignment, clips and scrolling, floating nodes and the tree's
// list helpers

#define N 16
static layz_node nodes[N];
// the measure functions' userdata
static float word_size = 10.0f;

// (each node's optional parts, kept here: zeroed with it)
static layz_cell cells[N];
static layz_rect rects[N];
static layz_transform transforms[N];
static layz_float floats[N];
static layz_scrollbar bars[N];

static layz_node * node(const int i)
{
    layz_node_init(&nodes[i], NULL);
    memset(&cells[i], 0, sizeof(cells[i])), memset(&rects[i], 0, sizeof(rects[i]));
    memset(&transforms[i], 0, sizeof(transforms[i])), memset(&floats[i], 0, sizeof(floats[i])), memset(&bars[i], 0, sizeof(bars[i]));
    return &nodes[i];
}

// (a node's parts, it pointed at them)
static layz_cell * cell(layz_node * const n) { return n->cell = &cells[n - nodes]; }
static layz_rect * rect(layz_node * const n) { return n->rect = &rects[n - nodes]; }
static layz_transform * tf(layz_node * const n) { return n->transform = &transforms[n - nodes]; }
static layz_float * flt(layz_node * const n) { return n->floating = &floats[n - nodes]; }
static layz_scrollbar * sbar(layz_node * const n) { return n->scrollbar = &bars[n - nodes]; }

static layz_sizing fixed(const float v) { return (layz_sizing){ .kind = layz_sizing_fixed, .value = v }; }
static layz_sizing grow(void) { return (layz_sizing){ .kind = layz_sizing_grow }; }


static void check_box(const layz_node * const n, const float x, const float y, const float w, const float h)
{
    TEST_ASSERT_EQUAL_FLOAT(x, n->bounds.min.x);
    TEST_ASSERT_EQUAL_FLOAT(y, n->bounds.min.y);
    TEST_ASSERT_EQUAL_FLOAT(x + w, n->bounds.max.x);
    TEST_ASSERT_EQUAL_FLOAT(y + h, n->bounds.max.y);
}

static void test_row_fits_its_children(void)
{
    layz_node * const root = node(0);
    root->padding = (layz_padding){ 4, 2, 6, 8 };
    root->gap = 3;
    layz_node * const a = node(1);
    layz_node * const b = node(2);
    a->width = fixed(10), a->height = fixed(20);
    b->width = fixed(30), b->height = fixed(5);
    layz_append_child(root, a);
    layz_append_child(root, b);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    check_box(root, 0, 0, 4 + 10 + 3 + 30 + 6, 2 + 20 + 8);
    check_box(a, 4, 2, 10, 20);
    check_box(b, 17, 2, 30, 5);
    TEST_ASSERT_EQUAL_FLOAT(53, root->content_size.x);
    TEST_ASSERT_EQUAL_FLOAT(30, root->content_size.y);
}

static void test_column_and_alignment(void)
{
    layz_node * const root = node(0);
    root->width = fixed(100), root->height = fixed(100);
    root->direction = layz_direction_column;
    root->align_x = layz_align_center;
    root->align_y = layz_align_end;
    layz_node * const a = node(1);
    layz_node * const b = node(2);
    a->width = fixed(20), a->height = fixed(10);
    b->width = fixed(40), b->height = fixed(30);
    layz_append_child(root, a);
    layz_append_child(root, b);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    // 40 tall: at the bottom; each centered across
    check_box(a, 40, 60, 20, 10);
    check_box(b, 30, 70, 40, 30);
}

static void test_grow_shares_room_and_respects_max(void)
{
    layz_node * const root = node(0);
    root->width = grow(), root->height = fixed(10);
    layz_node * const a = node(1);
    layz_node * const b = node(2);
    layz_node * const c = node(3);
    a->width = grow(), b->width = grow(), c->width = fixed(40);
    b->width.max = 50;
    a->height = b->height = c->height = grow();
    layz_append_child(root, a);
    layz_append_child(root, b);
    layz_append_child(root, c);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 300, 200, &word_size));
    // 260 left: b stops at 50, a takes the rest
    check_box(root, 0, 0, 300, 10);
    check_box(a, 0, 0, 210, 10);
    check_box(b, 210, 0, 50, 10);
    check_box(c, 260, 0, 40, 10);
}

static void test_grow_evens_out_smallest_first(void)
{
    layz_node * const root = node(0);
    root->width = fixed(100), root->height = fixed(10);
    layz_node * const a = node(1);
    layz_node * const b = node(2);
    a->width = grow(), b->width = grow();
    // b's content asks for 30: a grows to it first, then both evenly
    layz_node * const inside = node(3);
    inside->width = fixed(30);
    layz_append_child(b, inside);
    layz_append_child(root, a);
    layz_append_child(root, b);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 100, 100, &word_size));
    TEST_ASSERT_EQUAL_FLOAT(50, a->bounds.max.x - a->bounds.min.x);
    TEST_ASSERT_EQUAL_FLOAT(50, b->bounds.max.x - b->bounds.min.x);
}

static void test_percent(void)
{
    layz_node * const root = node(0);
    root->width = fixed(200), root->height = fixed(100);
    root->padding = (layz_padding){ 10, 10, 10, 10 };
    layz_node * const a = node(1);
    a->width = (layz_sizing){ .kind = layz_sizing_percent, .value = 0.25f };
    a->height = (layz_sizing){ .kind = layz_sizing_percent, .value = 0.5f };
    layz_append_child(root, a);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    check_box(a, 10, 10, 45, 40);
}

// text: words of 10, its natural width 60 (one line 10 tall); wrapped, as
// many lines as it takes
// (userdata: the word width)
static void words_width(const layz_node * const n, void * const userdata, float * const min, float * const width)
{
    (void)n;
    const float word = *(const float *)userdata;
    *min = word;
    *width = 6.0f * word;
}

static float words_height(const layz_node * const n, void * const userdata, const float width)
{
    (void)n;
    TEST_ASSERT_EQUAL_FLOAT(10.0f, *(const float *)userdata);
    const int per_line = width >= 10.0f ? (int)(width / 10.0f) : 1;
    const int lines = (6 + per_line - 1) / per_line;
    return 10.0f * (float)lines;
}

static const layz_node_vtable text_kind = { .kind = 1, .measure_width = words_width, .measure_height = words_height };

static void test_shrinks_largest_first_and_wraps_text(void)
{
    layz_node * const root = node(0);
    root->width = fixed(50), root->height = grow();
    layz_node * const text = node(1);
    layz_node_init(text, &text_kind);
    // a box that fits a fixed 10 (its min 10 too): only the text shrinks
    layz_node * const box = node(2);
    layz_node * const inside = node(3);
    inside->width = fixed(10);
    layz_append_child(box, inside);
    layz_append_child(root, text);
    layz_append_child(root, box);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    // 70 asked for in 50: the text (largest) shrinks to 40, four words a line
    TEST_ASSERT_EQUAL_FLOAT(40, text->bounds.max.x - text->bounds.min.x);
    TEST_ASSERT_EQUAL_FLOAT(20, text->bounds.max.y - text->bounds.min.y);
    TEST_ASSERT_EQUAL_FLOAT(10, box->bounds.max.x - box->bounds.min.x);
    TEST_ASSERT_EQUAL_FLOAT(40, box->bounds.min.x);
}

static void test_shrinks_no_further_than_mins(void)
{
    layz_node * const root = node(0);
    root->width = fixed(5), root->height = fixed(100);
    layz_node * const text = node(1);
    layz_node_init(text, &text_kind);
    layz_append_child(root, text);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    // its min (its longest word), a word a line, overflowing
    TEST_ASSERT_EQUAL_FLOAT(10, text->bounds.max.x - text->bounds.min.x);
    TEST_ASSERT_EQUAL_FLOAT(60, text->bounds.max.y - text->bounds.min.y);
}

static void test_clip_scrolls_and_doesnt_shrink(void)
{
    layz_node * const root = node(0);
    root->width = fixed(100), root->height = fixed(50);
    root->clip = layz_clip_x | layz_clip_y;
    root->scroll = (layz_point){ -30, -5 };
    layz_node * const wide = node(1);
    wide->width = fixed(80), wide->height = fixed(40);
    layz_node * const text = node(2);
    layz_node_init(text, &text_kind);
    layz_append_child(root, wide);
    layz_append_child(root, text);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    // 140 wide in 100: nothing shrinks; moved by the scroll
    check_box(wide, -30, -5, 80, 40);
    check_box(text, 50, -5, 60, 10);
    TEST_ASSERT_EQUAL_FLOAT(140, root->content_size.x);
    // visible: inside the root
    TEST_ASSERT_EQUAL_FLOAT(0, wide->visible.min.x);
    TEST_ASSERT_EQUAL_FLOAT(0, wide->visible.min.y);
    TEST_ASSERT_EQUAL_FLOAT(50, wide->visible.max.x);
    TEST_ASSERT_EQUAL_FLOAT(100, text->visible.max.x);
    TEST_ASSERT_EQUAL_FLOAT(5, text->visible.max.y);
}

static void test_clip_fits(void)
{
    layz_node * const root = node(0);
    root->width = fixed(100), root->height = fixed(50);
    root->clip = layz_clip_x | layz_clip_y;
    root->clip_fits = layz_true;
    layz_node * const wide = node(1);
    wide->width = fixed(80), wide->height = fixed(40);
    layz_node * const text = node(2);
    layz_node_init(text, &text_kind);
    text->width = (layz_sizing){ .kind = layz_sizing_grow };
    layz_append_child(root, wide);
    layz_append_child(root, text);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    // the text fits what's left (20: two words a line), as unclipped;
    // the fixed one doesn't shrink, the rest is cut off
    check_box(wide, 0, 0, 80, 40);
    check_box(text, 80, 0, 20, 30);
    TEST_ASSERT_EQUAL_FLOAT(0, text->visible.min.y);
    TEST_ASSERT_EQUAL_FLOAT(30, text->visible.max.y);
}

static void test_floating(void)
{
    layz_node * const root = node(0);
    root->width = fixed(200), root->height = fixed(100);
    root->clip = layz_clip_x | layz_clip_y;
    layz_node * const button = node(1);
    button->width = fixed(40), button->height = fixed(20);
    layz_node * const menu = node(2);
    layz_node * const tip = node(3);
    layz_node * const badge = node(4);
    // a menu under the button (out of the flow: the row is the button's)
    menu->width = fixed(60), menu->height = fixed(150);
    flt(menu)->kind = layz_floating_parent;
    flt(menu)->anchor = layz_anchor_top_left;
    flt(menu)->target_anchor = layz_anchor_bottom_left;
    // a tip at the menu's right (the menu comes later in the tree)
    tip->width = fixed(30), tip->height = fixed(10);
    flt(tip)->kind = layz_floating_node;
    flt(tip)->attach_to = menu;
    flt(tip)->anchor = layz_anchor_left;
    flt(tip)->target_anchor = layz_anchor_right;
    flt(tip)->offset = (layz_point){ 2, 0 };
    // a badge at the root's bottom right
    badge->width = fixed(10), badge->height = fixed(10);
    flt(badge)->kind = layz_floating_root;
    flt(badge)->anchor = layz_anchor_bottom_right;
    flt(badge)->target_anchor = layz_anchor_bottom_right;
    layz_append_child(root, tip);
    layz_append_child(root, button);
    layz_append_child(button, menu);
    layz_append_child(root, badge);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 300, 300, &word_size));
    check_box(button, 0, 0, 40, 20);
    check_box(menu, 0, 20, 60, 150);
    check_box(tip, 62, 90, 30, 10);
    check_box(badge, 190, 90, 10, 10);
    // the menu escapes the root's clip (into the area)
    TEST_ASSERT_EQUAL_FLOAT(170, menu->visible.max.y);

    // attached to each other, or to nothing: errors
    flt(menu)->kind = layz_floating_node;
    flt(menu)->attach_to = tip;
    TEST_ASSERT_EQUAL(layz_error, layz_layout(root, 300, 300, &word_size));
    flt(menu)->attach_to = NULL;
    TEST_ASSERT_EQUAL(layz_error, layz_layout(root, 300, 300, &word_size));
}

static void test_list_helpers(void)
{
    layz_node * const p = node(0);
    layz_node * const a = node(1);
    layz_node * const b = node(2);
    layz_node * const c = node(3);
    layz_node * const d = node(4);
    layz_append_child(p, b);
    layz_prepend_child(p, a);
    layz_insert_after(b, d);
    layz_insert_before(d, c);
    const layz_node * order[4] = { a, b, c, d };
    int i = 0;
    for (const layz_node * n = p->first_child; n != NULL; n = n->next, i++)
    {
        TEST_ASSERT_EQUAL_PTR(order[i], n);
        TEST_ASSERT_EQUAL_PTR(p, n->parent);
        TEST_ASSERT_EQUAL_PTR(i > 0 ? order[i - 1] : NULL, n->prev);
    }
    TEST_ASSERT_EQUAL(4, i);
    TEST_ASSERT_EQUAL_PTR(d, p->last_child);
    layz_remove(a);
    layz_remove(d);
    layz_remove(c);
    TEST_ASSERT_EQUAL_PTR(b, p->first_child);
    TEST_ASSERT_EQUAL_PTR(b, p->last_child);
    TEST_ASSERT_NULL(b->next);
    TEST_ASSERT_NULL(b->prev);
    TEST_ASSERT_NULL(a->parent);
    layz_remove(b);
    TEST_ASSERT_NULL(p->first_child);
    TEST_ASSERT_NULL(p->last_child);
    TEST_ASSERT_EQUAL(layz_error, layz_layout(NULL, 1, 1, &word_size));
}

// a root with a row of two boxes, the second holding a floating menu (and a
// submenu attached to it), and a floating tip at order -1 (still above the
// flow, below the menus)
static void layered_tree(void)
{
    layz_node * const root = node(0);
    root->width = fixed(100), root->height = fixed(100);
    layz_node * const a = node(1);
    layz_node * const b = node(2);
    a->width = fixed(40), a->height = fixed(40);
    b->width = fixed(40), b->height = fixed(40);
    layz_node * const menu = node(3);
    menu->width = fixed(30), menu->height = fixed(50);
    flt(menu)->kind = layz_floating_parent;
    flt(menu)->target_anchor = layz_anchor_bottom_left;
    layz_node * const item = node(4);
    item->width = fixed(30), item->height = fixed(10);
    layz_node * const sub = node(5);
    sub->width = fixed(20), sub->height = fixed(20);
    flt(sub)->kind = layz_floating_node;
    flt(sub)->attach_to = item;
    flt(sub)->target_anchor = layz_anchor_right;
    layz_node * const tip = node(6);
    tip->width = fixed(10), tip->height = fixed(10);
    flt(tip)->kind = layz_floating_root;
    flt(tip)->order = -1;
    layz_append_child(root, sub);
    layz_append_child(root, a);
    layz_append_child(root, b);
    layz_append_child(b, menu);
    layz_append_child(menu, item);
    layz_append_child(root, tip);
}

static void test_paint_order(void)
{
    layered_tree();
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(&nodes[0], 100, 100, &word_size));
    // the flow, then the tip (order -1), the menu, the submenu (placed after
    // the menu it's attached in, though first in the tree)
    const int expected[7] = { 0, 1, 2, 6, 3, 4, 5 };
    layz_iter it;
    layz_iter_init(&it, &nodes[0]);
    int i = 0;
    for (layz_node * n; (n = layz_iter_next(&it)) != NULL; i++)
    {
        TEST_ASSERT_TRUE(i < 7);
        TEST_ASSERT_EQUAL_PTR(&nodes[expected[i]], n);
    }
    TEST_ASSERT_EQUAL(7, i);

    // a higher order paints the tip last
    flt(&nodes[6])->order = 1;
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(&nodes[0], 100, 100, &word_size));
    layz_iter_init(&it, &nodes[0]);
    layz_node * last = NULL;
    for (layz_node * n; (n = layz_iter_next(&it)) != NULL;) last = n;
    TEST_ASSERT_EQUAL_PTR(&nodes[6], last);
}

static void test_hit(void)
{
    layered_tree();
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(&nodes[0], 100, 100, &word_size));
    // b at (40, 0); its menu below it at (40, 40), item at its top; the
    // submenu at the item's right (70, 35); the tip at the root's top left
    TEST_ASSERT_EQUAL_PTR(&nodes[1], layz_hit(&nodes[0], (layz_point){ 20, 20 }));
    TEST_ASSERT_EQUAL_PTR(&nodes[4], layz_hit(&nodes[0], (layz_point){ 45, 45 }));
    TEST_ASSERT_EQUAL_PTR(&nodes[3], layz_hit(&nodes[0], (layz_point){ 45, 80 }));
    TEST_ASSERT_EQUAL_PTR(&nodes[5], layz_hit(&nodes[0], (layz_point){ 75, 45 }));
    TEST_ASSERT_EQUAL_PTR(&nodes[6], layz_hit(&nodes[0], (layz_point){ 5, 5 }));
    TEST_ASSERT_EQUAL_PTR(&nodes[0], layz_hit(&nodes[0], (layz_point){ 90, 90 }));
    TEST_ASSERT_NULL(layz_hit(&nodes[0], (layz_point){ 150, 10 }));

    // passed through (pointer-events: none): what's under it, its children
    // for themselves; the root passed through too: nothing
    nodes[4].pass_through = layz_true;
    TEST_ASSERT_EQUAL_PTR(&nodes[3], layz_hit(&nodes[0], (layz_point){ 45, 45 }));
    nodes[3].pass_through = layz_true;
    TEST_ASSERT_EQUAL_PTR(&nodes[0], layz_hit(&nodes[0], (layz_point){ 45, 45 }));
    TEST_ASSERT_EQUAL_PTR(&nodes[5], layz_hit(&nodes[0], (layz_point){ 75, 45 }));
    nodes[0].pass_through = layz_true;
    TEST_ASSERT_NULL(layz_hit(&nodes[0], (layz_point){ 90, 90 }));
    nodes[0].pass_through = nodes[3].pass_through = nodes[4].pass_through = layz_false;

    // clipped away: not hit where it isn't visible
    layz_node * const root = node(0);
    root->width = fixed(50), root->height = fixed(50);
    root->clip = layz_clip_x;
    layz_node * const wide = node(1);
    wide->width = fixed(80), wide->height = fixed(10);
    layz_append_child(root, wide);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 100, 100, &word_size));
    TEST_ASSERT_EQUAL_PTR(wide, layz_hit(root, (layz_point){ 45, 5 }));
    TEST_ASSERT_NULL(layz_hit(root, (layz_point){ 60, 5 }));
}

static void test_scroll_range(void)
{
    layz_node * const root = node(0);
    root->width = fixed(100), root->height = fixed(50);
    root->clip = layz_clip_y;
    root->direction = layz_direction_column;
    for (int i = 1; i <= 4; i++)
    {
        layz_node * const row = node(i);
        row->width = fixed(100), row->height = fixed(30);
        layz_append_child(root, row);
    }
    root->scroll = (layz_point){ -500, -500 };
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 100, 100, &word_size));
    // 120 of rows in 50: from -70 to 0; x isn't clipped: 0
    TEST_ASSERT_EQUAL_FLOAT(0, layz_scroll_min(root).x);
    TEST_ASSERT_EQUAL_FLOAT(-70, layz_scroll_min(root).y);
    layz_clamp_scroll(root);
    TEST_ASSERT_EQUAL_FLOAT(0, root->scroll.x);
    TEST_ASSERT_EQUAL_FLOAT(-70, root->scroll.y);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 100, 100, &word_size));
    // the last row (at 90) scrolled up to show its bottom at the root's
    TEST_ASSERT_EQUAL_FLOAT(20, nodes[4].bounds.min.y);
    root->scroll.y = 10;
    layz_clamp_scroll(root);
    TEST_ASSERT_EQUAL_FLOAT(0, root->scroll.y);
}

static void test_aspect(void)
{
    // a 2:1 image growing across a 200 column: 100 tall, then held to 80
    layz_node * const root = node(0);
    root->width = fixed(200);
    root->direction = layz_direction_column;
    layz_node * const image = node(1);
    image->width = grow();
    image->aspect = 2.0f;
    layz_node * const below = node(2);
    below->width = fixed(10), below->height = fixed(10);
    layz_append_child(root, image);
    layz_append_child(root, below);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    check_box(image, 0, 0, 200, 100);
    check_box(below, 0, 100, 10, 10);
    TEST_ASSERT_EQUAL_FLOAT(110, root->bounds.max.y);
    image->height.max = 80;
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    check_box(image, 0, 0, 200, 80);
}

static void test_floating_clipped(void)
{
    layz_node * const root = node(0);
    root->width = fixed(100), root->height = fixed(100);
    layz_node * const view = node(1);
    view->width = fixed(50), view->height = fixed(50);
    view->clip = layz_clip_x | layz_clip_y;
    layz_node * const menu = node(2);
    menu->width = fixed(40), menu->height = fixed(40);
    flt(menu)->kind = layz_floating_parent;
    flt(menu)->offset = (layz_point){ 30, 30 };
    layz_append_child(root, view);
    layz_append_child(view, menu);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 100, 100, &word_size));
    // escaping the view's clip
    TEST_ASSERT_EQUAL_FLOAT(70, menu->visible.max.x);
    flt(menu)->clipped = layz_true;
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 100, 100, &word_size));
    TEST_ASSERT_EQUAL_FLOAT(30, menu->visible.min.x);
    TEST_ASSERT_EQUAL_FLOAT(50, menu->visible.max.x);
    TEST_ASSERT_EQUAL_FLOAT(50, menu->visible.max.y);
    TEST_ASSERT_EQUAL_PTR(menu, layz_hit(root, (layz_point){ 45, 45 }));
    TEST_ASSERT_EQUAL_PTR(root, layz_hit(root, (layz_point){ 60, 60 }));
}

static void test_snap(void)
{
    // three thirds of 100: edges on whole pixels, still meeting
    layz_node * const root = node(0);
    root->width = fixed(100), root->height = fixed(10);
    for (int i = 1; i <= 3; i++)
    {
        layz_node * const third = node(i);
        third->width = grow(), third->height = grow();
        layz_append_child(root, third);
    }
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 100, 100, &word_size));
    TEST_ASSERT_TRUE(nodes[1].bounds.max.x != (float)(int)nodes[1].bounds.max.x);
    layz_snap(root, 1.0f);
    TEST_ASSERT_EQUAL_FLOAT(33, nodes[1].bounds.max.x);
    TEST_ASSERT_EQUAL_FLOAT(33, nodes[2].bounds.min.x);
    TEST_ASSERT_EQUAL_FLOAT(67, nodes[2].bounds.max.x);
    TEST_ASSERT_EQUAL_FLOAT(67, nodes[3].bounds.min.x);
    TEST_ASSERT_EQUAL_FLOAT(100, nodes[3].bounds.max.x);
    TEST_ASSERT_EQUAL_FLOAT(67, nodes[3].visible.min.x);
    // on half pixels at scale 2
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 100, 100, &word_size));
    layz_snap(root, 2.0f);
    TEST_ASSERT_EQUAL_FLOAT(33.5f, nodes[1].bounds.max.x);
    TEST_ASSERT_EQUAL_FLOAT(66.5f, nodes[2].bounds.max.x);
}

static void test_safety(void)
{
    layz_node * const root = node(0);
    layz_node * const a = node(1);
    layz_node * const b = node(2);
    layz_node * const c = node(3);
    TEST_ASSERT_EQUAL(layz_ok, layz_append_child(root, a));
    TEST_ASSERT_EQUAL(layz_ok, layz_append_child(a, b));
    // already in a tree; in itself; next to a node outside any tree
    TEST_ASSERT_EQUAL(layz_error, layz_append_child(root, b));
    TEST_ASSERT_EQUAL(layz_error, layz_prepend_child(b, root));
    TEST_ASSERT_EQUAL(layz_error, layz_append_child(a, a));
    TEST_ASSERT_EQUAL(layz_error, layz_insert_before(root, c));
    TEST_ASSERT_EQUAL(layz_error, layz_insert_after(b, a));
    TEST_ASSERT_EQUAL_PTR(a, root->first_child);
    TEST_ASSERT_EQUAL_PTR(b, a->first_child);
    TEST_ASSERT_EQUAL(layz_ok, layz_insert_after(b, c));
    TEST_ASSERT_EQUAL_PTR(c, a->last_child);

    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 100, 100, &word_size));
    const float nan = 0.0f / 0.0f;
    TEST_ASSERT_EQUAL(layz_error, layz_layout(root, nan, 100, &word_size));
    TEST_ASSERT_EQUAL(layz_error, layz_layout(root, 100, -1, &word_size));
    c->padding.left = -1;
    TEST_ASSERT_EQUAL(layz_error, layz_layout(root, 100, 100, &word_size));
    c->padding.left = 0;
    b->width = fixed(nan);
    TEST_ASSERT_EQUAL(layz_error, layz_layout(root, 100, 100, &word_size));
    b->width = fixed(10);
    b->direction = 7;
    TEST_ASSERT_EQUAL(layz_error, layz_layout(root, 100, 100, &word_size));
    b->direction = layz_direction_row;
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 100, 100, &word_size));
}

// events: a log of (node id, kind, button) and the scroll deltas
typedef struct logged { layz_u32 id, kind, button; layz_point delta; layz_u32 mods; } logged;
static logged event_log[64];
static int event_log_n;

static void log_event(layz_node * const n, void * const userdata, const layz_event * const e)
{
    TEST_ASSERT_EQUAL_PTR(&word_size, userdata);
    TEST_ASSERT_TRUE(event_log_n < 64);
    event_log[event_log_n++] = (logged){ n->id, e->kind, e->button, e->delta, e->mods };
}

static const layz_node_vtable handler_kind = { .kind = 2, .handle_event = log_event };

static layz_node * handler(const int i, const layz_u32 id, const layz_events events)
{
    layz_node * const n = node(i);
    layz_node_init(n, &handler_kind);
    n->id = id;
    n->events = events;
    return n;
}

static void expect_log(const int n, const layz_u32 (*expected)[3])
{
    TEST_ASSERT_EQUAL(n, event_log_n);
    for (int i = 0; i < n; i++)
    {
        TEST_ASSERT_EQUAL(expected[i][0], event_log[i].id);
        TEST_ASSERT_EQUAL(expected[i][1], event_log[i].kind);
        TEST_ASSERT_EQUAL(expected[i][2], event_log[i].button);
    }
    event_log_n = 0;
}

// an input api of options (NULL: the defaults), its memory kept to the end
static unsigned char api_memory[8][16384] __attribute__((aligned(16)));
static int api_memory_n;

static layz_api * new_api(const layz_options * const options)
{
    layz_size size = 0;
    TEST_ASSERT_EQUAL(layz_alloc, layz_api_init(NULL, options, 0, NULL, &size));
    TEST_ASSERT_TRUE(size <= sizeof(api_memory[0]));
    layz_api * api = NULL;
    TEST_ASSERT_EQUAL(layz_ok, layz_api_init(&api, options, sizeof(api_memory[0]), api_memory[api_memory_n++ % 8], &size));
    return api;
}

static void input(layz_api * const api, layz_node * const root, const layz_input in, const float dt)
{
    TEST_ASSERT_EQUAL(layz_ok, layz_update(api, root, &in, dt, &word_size));
}

static void pointer(layz_api * const api, layz_node * const root, const float x, const float y, const layz_button buttons)
{
    input(api, root, (layz_input){ .mouse = { x, y }, .buttons = buttons }, 0.016f);
}

static void wheel(layz_api * const api, layz_node * const root, const float x, const float y, const float dy)
{
    input(api, root, (layz_input){ .mouse = { x, y }, .wheel = { 0, dy } }, 0.016f);
}

static void test_clicks(void)
{
    // a card (10) holding a button (11) holding a label (no id, no events)
    layz_node * const root = node(0);
    root->width = fixed(200), root->height = fixed(200);
    layz_node * const card = handler(1, 10, layz_events_click);
    card->width = fixed(100), card->height = fixed(100);
    card->padding = (layz_padding){ 10, 10, 10, 10 };
    layz_node * const button = handler(2, 11, layz_events_click);
    button->width = fixed(50), button->height = fixed(20);
    layz_node * const label = node(3);
    label->width = fixed(20), label->height = fixed(10);
    layz_append_child(root, card);
    layz_append_child(card, button);
    layz_append_child(button, label);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 200, 200, &word_size));
    layz_api * const api = new_api(NULL);
    event_log_n = 0;

    // on the label: the button, then the card (bubbling)
    pointer(api, root, 15, 15, layz_button_left);
    pointer(api, root, 16, 15, 0);
    const layz_u32 both[6][3] = {
        { 11, layz_event_press, layz_button_left }, { 10, layz_event_press, layz_button_left },
        { 11, layz_event_release, layz_button_left }, { 10, layz_event_release, layz_button_left },
        { 11, layz_event_click, layz_button_left }, { 10, layz_event_click, layz_button_left },
    };
    expect_log(6, both);

    // released off the button (still on the card): the card's click alone
    pointer(api, root, 15, 15, layz_button_right);
    pointer(api, root, 80, 80, 0);
    const layz_u32 off[5][3] = {
        { 11, layz_event_press, layz_button_right }, { 10, layz_event_press, layz_button_right },
        { 11, layz_event_release, layz_button_right }, { 10, layz_event_release, layz_button_right },
        { 10, layz_event_click, layz_button_right },
    };
    expect_log(5, off);

    // the button stops clicks: the card hears nothing
    button->events |= layz_events_click_stop;
    pointer(api, root, 15, 15, layz_button_middle);
    pointer(api, root, 15, 15, 0);
    const layz_u32 stopped[3][3] = {
        { 11, layz_event_press, layz_button_middle }, { 11, layz_event_release, layz_button_middle }, { 11, layz_event_click, layz_button_middle },
    };
    expect_log(3, stopped);

    // a backdrop over everything that stops clicks, unhandled: nothing
    layz_node * const backdrop = node(4);
    backdrop->width = fixed(200), backdrop->height = fixed(200);
    flt(backdrop)->kind = layz_floating_root;
    backdrop->events = layz_events_click_stop;
    layz_append_child(root, backdrop);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 200, 200, &word_size));
    pointer(api, root, 15, 15, layz_button_left);
    pointer(api, root, 15, 15, 0);
    TEST_ASSERT_EQUAL(0, event_log_n);

    // no id: no clicks
    layz_remove(backdrop);
    button->id = 0;
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 200, 200, &word_size));
    pointer(api, root, 15, 15, layz_button_left);
    pointer(api, root, 15, 15, 0);
    TEST_ASSERT_EQUAL(0, event_log_n);
}

static void test_hover(void)
{
    // a panel (20) holding a and b (21, 22), all hovered
    layz_node * const root = node(0);
    root->width = fixed(200), root->height = fixed(100);
    layz_node * const panel = handler(1, 20, layz_events_hover);
    panel->width = fixed(100), panel->height = fixed(50);
    layz_node * const a = handler(2, 21, layz_events_hover);
    layz_node * const b = handler(3, 22, layz_events_hover);
    a->width = fixed(50), a->height = fixed(50);
    b->width = fixed(50), b->height = fixed(50);
    layz_append_child(root, panel);
    layz_append_child(panel, a);
    layz_append_child(panel, b);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 200, 100, &word_size));
    layz_api * const api = new_api(NULL);
    event_log_n = 0;

    pointer(api, root, 10, 10, 0);
    const layz_u32 in[2][3] = { { 20, layz_event_enter, 0 }, { 21, layz_event_enter, 0 } };
    expect_log(2, in);
    pointer(api, root, 12, 10, 0);
    TEST_ASSERT_EQUAL(0, event_log_n);
    pointer(api, root, 60, 10, 0);
    const layz_u32 across[2][3] = { { 21, layz_event_leave, 0 }, { 22, layz_event_enter, 0 } };
    expect_log(2, across);
    pointer(api, root, 150, 10, 0);
    const layz_u32 out[2][3] = { { 22, layz_event_leave, 0 }, { 20, layz_event_leave, 0 } };
    expect_log(2, out);

    // a stops hover: the panel isn't hovered through it
    a->events |= layz_events_hover_stop;
    pointer(api, root, 10, 10, 0);
    const layz_u32 stopped[1][3] = { { 21, layz_event_enter, 0 } };
    expect_log(1, stopped);
}

static void test_wheel(void)
{
    // a page (30, 100 tall, 180 of content) holding a list (31, 50 tall,
    // 70 of content), both scrolling handlers
    layz_node * const page = handler(0, 30, layz_events_scroll);
    page->width = fixed(100), page->height = fixed(100);
    page->direction = layz_direction_column;
    page->clip = layz_clip_y;
    layz_node * const list = handler(1, 31, layz_events_scroll);
    list->width = fixed(100), list->height = fixed(50);
    list->clip = layz_clip_y;
    list->direction = layz_direction_column;
    layz_node * const rows = node(2);
    rows->width = fixed(100), rows->height = fixed(70);
    layz_node * const rest = node(3);
    rest->width = fixed(100), rest->height = fixed(130);
    layz_append_child(page, list);
    layz_append_child(list, rows);
    layz_append_child(page, rest);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(page, 100, 100, &word_size));
    layz_api * const api = new_api(NULL);
    event_log_n = 0;

    // 30 down in the list: 20 for it (its range), 10 on to the page
    wheel(api, page, 10, 10, -30);
    TEST_ASSERT_EQUAL(2, event_log_n);
    TEST_ASSERT_EQUAL(31, event_log[0].id);
    TEST_ASSERT_EQUAL_FLOAT(-20, event_log[0].delta.y);
    TEST_ASSERT_EQUAL(30, event_log[1].id);
    TEST_ASSERT_EQUAL_FLOAT(-10, event_log[1].delta.y);
    event_log_n = 0;

    // the list at its end: all of it for the page
    list->scroll.y = -20;
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(page, 100, 100, &word_size));
    wheel(api, page, 10, 10, -30);
    TEST_ASSERT_EQUAL(1, event_log_n);
    TEST_ASSERT_EQUAL(30, event_log[0].id);
    TEST_ASSERT_EQUAL_FLOAT(-30, event_log[0].delta.y);
    event_log_n = 0;

    // the list stops scroll: none for the page
    list->events |= layz_events_scroll_stop;
    wheel(api, page, 10, 10, -30);
    TEST_ASSERT_EQUAL(0, event_log_n);
}

static void expect_kinds(const int n, const layz_u32 (*expected)[2])
{
    TEST_ASSERT_EQUAL(n, event_log_n);
    for (int i = 0; i < n; i++)
    {
        TEST_ASSERT_EQUAL(expected[i][0], event_log[i].id);
        TEST_ASSERT_EQUAL(expected[i][1], event_log[i].kind);
    }
    event_log_n = 0;
}

static void touch(layz_api * const api, layz_node * const root, const layz_touch * const touches, const layz_u32 n, const float dt)
{
    input(api, root, (layz_input){ .mouse = { -100, -100 }, .touches = touches, .touches_n = n }, dt);
}

static void test_mouse_drag(void)
{
    // a draggable card (40) holding a button (41); a scroll view (42)
    layz_node * const root = node(0);
    root->width = fixed(300), root->height = fixed(100);
    layz_node * const card = handler(1, 40, layz_events_drag);
    card->width = fixed(100), card->height = fixed(100);
    layz_node * const button = handler(2, 41, layz_events_click);
    button->width = fixed(50), button->height = fixed(50);
    layz_node * const view = handler(3, 42, layz_events_scroll);
    view->width = fixed(100), view->height = fixed(100);
    view->clip = layz_clip_y;
    layz_node * const tall = node(4);
    tall->width = fixed(100), tall->height = fixed(500);
    layz_append_child(root, card);
    layz_append_child(card, button);
    layz_append_child(root, view);
    layz_append_child(view, tall);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 300, 100, &word_size));
    layz_api * const api = new_api(NULL);
    event_log_n = 0;

    // pressed on the button, dragged: its click cancelled, the card dragged
    pointer(api, root, 10, 10, layz_button_left);
    pointer(api, root, 14, 10, layz_button_left);
    pointer(api, root, 30, 10, layz_button_left);
    pointer(api, root, 35, 12, layz_button_left);
    pointer(api, root, 35, 12, 0);
    const layz_u32 dragged[5][2] = {
        { 41, layz_event_press }, { 41, layz_event_cancel }, { 40, layz_event_drag }, { 40, layz_event_drag }, { 40, layz_event_drag },
    };
    TEST_ASSERT_EQUAL_FLOAT(20, event_log[2].delta.x);
    TEST_ASSERT_EQUAL_FLOAT(5, event_log[3].delta.x);
    TEST_ASSERT_EQUAL_FLOAT(2, event_log[3].delta.y);
    expect_kinds(5, dragged);

    // a mouse drag on the scroll view: nothing (only scrollbars scroll)
    pointer(api, root, 150, 50, layz_button_left);
    pointer(api, root, 150, 10, layz_button_left);
    pointer(api, root, 150, 10, 0);
    TEST_ASSERT_EQUAL(0, event_log_n);
}

// a 90 by 100 view (50) of 400, its bar (51) beside it
static void scrolled_view(const float scroll)
{
    layz_node * const root = node(0);
    root->width = fixed(100), root->height = fixed(100);
    layz_node * const view = handler(1, 50, layz_events_scroll);
    view->width = fixed(90), view->height = fixed(100);
    view->clip = layz_clip_y;
    view->scroll.y = scroll;
    layz_node * const tall = node(2);
    tall->width = fixed(90), tall->height = fixed(400);
    layz_node * const bar = node(3);
    bar->id = 51;
    bar->width = fixed(10), bar->height = fixed(100);
    sbar(bar)->of = view;
    sbar(bar)->axis = layz_direction_column;
    sbar(bar)->thumb_min = 10;
    layz_append_child(root, view);
    layz_append_child(view, tall);
    layz_append_child(root, bar);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 100, 100, &word_size));
}

static void test_scrollbar(void)
{
    scrolled_view(0);
    // the thumb: 100 / 400 of the bar, at its top
    layz_bounds thumb = layz_scrollbar_thumb(&nodes[3]);
    TEST_ASSERT_EQUAL_FLOAT(0, thumb.min.y);
    TEST_ASSERT_EQUAL_FLOAT(25, thumb.max.y);
    TEST_ASSERT_EQUAL_FLOAT(90, thumb.min.x);
    layz_api * const api = new_api(NULL);
    event_log_n = 0;

    // the thumb dragged 15 (of its 75 of room): 60 (of 300) of content;
    // held still, then let go: no momentum
    pointer(api, &nodes[0], 95, 10, layz_button_left);
    pointer(api, &nodes[0], 95, 25, layz_button_left);
    input(api, &nodes[0], (layz_input){ .mouse = { 95, 25 }, .buttons = layz_button_left }, 0.2f);
    pointer(api, &nodes[0], 95, 25, 0);
    TEST_ASSERT_EQUAL(1, event_log_n);
    TEST_ASSERT_EQUAL(50, event_log[0].id);
    TEST_ASSERT_EQUAL(layz_event_scroll, event_log[0].kind);
    TEST_ASSERT_EQUAL_FLOAT(-60, event_log[0].delta.y);
    event_log_n = 0;

    // let go while moving: momentum the same way
    pointer(api, &nodes[0], 95, 10, layz_button_left);
    pointer(api, &nodes[0], 95, 25, layz_button_left);
    pointer(api, &nodes[0], 95, 25, 0);
    TEST_ASSERT_EQUAL(2, event_log_n);
    TEST_ASSERT_TRUE(event_log[1].delta.y < 0.0f);
    pointer(api, &nodes[0], 95, 25, 0);
    TEST_ASSERT_TRUE(event_log_n == 3 && event_log[2].delta.y < 0.0f);
    // a press stops it
    pointer(api, &nodes[0], 50, 50, layz_button_left);
    pointer(api, &nodes[0], 50, 50, 0);
    pointer(api, &nodes[0], 50, 50, 0);
    TEST_ASSERT_EQUAL(3, event_log_n);
    event_log_n = 0;

    // scrolled there: the thumb with it
    scrolled_view(-60);
    thumb = layz_scrollbar_thumb(&nodes[3]);
    TEST_ASSERT_EQUAL_FLOAT(15, thumb.min.y);
    // pressed below the thumb: a page down; above it: up (to the top)
    pointer(api, &nodes[0], 95, 90, layz_button_left);
    pointer(api, &nodes[0], 95, 90, 0);
    pointer(api, &nodes[0], 95, 5, layz_button_left);
    pointer(api, &nodes[0], 95, 5, 0);
    TEST_ASSERT_EQUAL(2, event_log_n);
    TEST_ASSERT_EQUAL_FLOAT(-100, event_log[0].delta.y);
    TEST_ASSERT_EQUAL_FLOAT(60, event_log[1].delta.y);
}

static void test_taps(void)
{
    layz_node * const root = handler(0, 60, layz_events_tap);
    root->width = fixed(100), root->height = fixed(100);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 100, 100, &word_size));
    layz_api * const api = new_api(NULL);
    event_log_n = 0;
    const layz_touch at[1] = { { 7, { 10, 10 }, layz_true } };

    // down and up: a tap
    touch(api, root, at, 1, 0.016f);
    touch(api, root, NULL, 0, 0.016f);
    const layz_u32 tapped[3][2] = { { 60, layz_event_press }, { 60, layz_event_release }, { 60, layz_event_tap } };
    expect_kinds(3, tapped);

    // held: a long press, and no tap after it
    touch(api, root, at, 1, 0.016f);
    touch(api, root, at, 1, 0.3f);
    touch(api, root, at, 1, 0.3f);
    touch(api, root, NULL, 0, 0.016f);
    const layz_u32 held[3][2] = { { 60, layz_event_press }, { 60, layz_event_long_press }, { 60, layz_event_release } };
    expect_kinds(3, held);

    // moved off: cancelled
    const layz_touch moved[1] = { { 7, { 40, 10 }, layz_true } };
    touch(api, root, at, 1, 0.016f);
    touch(api, root, moved, 1, 0.016f);
    touch(api, root, NULL, 0, 0.016f);
    const layz_u32 cancelled[2][2] = { { 60, layz_event_press }, { 60, layz_event_cancel } };
    expect_kinds(2, cancelled);
}

static void test_finger_scroll_and_momentum(void)
{
    layz_node * const page = handler(0, 70, layz_events_scroll);
    page->width = fixed(100), page->height = fixed(100);
    page->clip = layz_clip_y;
    layz_node * const tall = node(1);
    tall->width = fixed(100), tall->height = fixed(1000);
    layz_append_child(page, tall);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(page, 100, 100, &word_size));
    layz_api * const api = new_api(NULL);
    event_log_n = 0;

    // up 20 a frame: the content follows (past the slop: from the press)
    const layz_touch path[3] = { { 3, { 50, 80 }, layz_true }, { 3, { 50, 60 }, layz_true }, { 3, { 50, 40 }, layz_true } };
    for (int i = 0; i < 3; i++) touch(api, page, &path[i], 1, 0.016f);
    TEST_ASSERT_EQUAL(2, event_log_n);
    TEST_ASSERT_EQUAL_FLOAT(-20, event_log[0].delta.y);
    TEST_ASSERT_EQUAL_FLOAT(-20, event_log[1].delta.y);
    event_log_n = 0;

    // let go moving: momentum, slowing, then stopping
    touch(api, page, NULL, 0, 0.016f);
    TEST_ASSERT_EQUAL(1, event_log_n);
    float last = event_log[0].delta.y;
    TEST_ASSERT_TRUE(last < 0.0f);
    event_log_n = 0;
    int frames = 0;
    for (; frames < 200; frames++)
    {
        touch(api, page, NULL, 0, 0.016f);
        if (event_log_n == 0) break;
        TEST_ASSERT_TRUE(event_log[0].delta.y < 0.0f && event_log[0].delta.y > last);
        last = event_log[0].delta.y;
        event_log_n = 0;
    }
    TEST_ASSERT_TRUE(frames > 5 && frames < 200);
}

// drag_held (text selection's): the mouse's drag; a finger's only once it's
// long pressed (before, it scrolls); a draggable nearer first. The pointer's
// events carry the modifiers held.
static void test_drag_held(void)
{
    // a page (90) scrolling and drag_held, holding a draggable card (91)
    layz_node * const page = handler(0, 90, layz_events_scroll | layz_events_drag_held | layz_events_tap | layz_events_click);
    page->width = fixed(100), page->height = fixed(100);
    page->direction = layz_direction_column;
    page->clip = layz_clip_y;
    layz_node * const card = handler(1, 91, layz_events_drag);
    card->width = fixed(100), card->height = fixed(20);
    layz_node * const tall = node(2);
    tall->width = fixed(100), tall->height = fixed(1000);
    layz_append_child(page, card);
    layz_append_child(page, tall);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(page, 100, 100, &word_size));
    layz_api * const api = new_api(NULL);
    event_log_n = 0;

    // the mouse, with Shift: the page dragged, its press Shift's
    input(api, page, (layz_input){ .mouse = { 50, 60 }, .buttons = layz_button_left, .mods = LAYZ_MOD_SHIFT }, 0.016f);
    TEST_ASSERT_EQUAL(1, event_log_n);
    TEST_ASSERT_EQUAL(layz_event_press, event_log[0].kind);
    TEST_ASSERT_EQUAL(LAYZ_MOD_SHIFT, event_log[0].mods);
    event_log_n = 0;
    pointer(api, page, 50, 80, layz_button_left);
    pointer(api, page, 50, 80, 0);
    const layz_u32 dragged[3][2] = { { 90, layz_event_cancel }, { 90, layz_event_drag }, { 90, layz_event_drag } };
    expect_kinds(3, dragged);
    // on the card: the card's
    pointer(api, page, 50, 10, layz_button_left);
    pointer(api, page, 50, 40, layz_button_left);
    pointer(api, page, 50, 40, 0);
    TEST_ASSERT_EQUAL(91, event_log[2].id);
    TEST_ASSERT_EQUAL(layz_event_drag, event_log[2].kind);
    event_log_n = 0;

    // a finger's quick drag: scrolled
    const layz_touch quick[2] = { { 4, { 50, 80 }, layz_true }, { 4, { 50, 50 }, layz_true } };
    for (int i = 0; i < 2; i++) touch(api, page, &quick[i], 1, 0.016f);
    touch(api, page, NULL, 0, 0.016f);
    TEST_ASSERT_TRUE(event_log_n >= 3);
    TEST_ASSERT_EQUAL(layz_event_scroll, event_log[2].kind);
    for (int i = 0; i < 200 && event_log_n > 0; i++)
    {
        event_log_n = 0;
        touch(api, page, NULL, 0, 0.016f);
    }
    event_log_n = 0;

    // held, then moved: a long press, then the page dragged
    const layz_touch held = { 5, { 50, 80 }, layz_true }, moved = { 5, { 50, 50 }, layz_true };
    for (int i = 0; i < 40; i++) touch(api, page, &held, 1, 0.016f);
    touch(api, page, &moved, 1, 0.016f);
    touch(api, page, NULL, 0, 0.016f);
    const layz_u32 long_dragged[5][2] = {
        { 90, layz_event_press }, { 90, layz_event_long_press }, { 90, layz_event_cancel }, { 90, layz_event_drag }, { 90, layz_event_drag },
    };
    expect_kinds(5, long_dragged);
}

static void test_pinch(void)
{
    layz_node * const root = handler(0, 80, layz_events_pinch);
    root->width = fixed(100), root->height = fixed(100);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 100, 100, &word_size));
    layz_api * const api = new_api(NULL);
    event_log_n = 0;

    const layz_touch one[1] = { { 1, { 40, 50 }, layz_true } };
    const layz_touch two[2] = { { 1, { 40, 50 }, layz_true }, { 2, { 60, 50 }, layz_true } };
    const layz_touch wide[2] = { { 1, { 30, 50 }, layz_true }, { 2, { 70, 50 }, layz_true } };
    touch(api, root, one, 1, 0.016f);
    touch(api, root, two, 2, 0.016f);
    touch(api, root, wide, 2, 0.016f);
    touch(api, root, one, 1, 0.016f);
    touch(api, root, NULL, 0, 0.016f);
    TEST_ASSERT_EQUAL(3, event_log_n);
    TEST_ASSERT_EQUAL(layz_event_pinch, event_log[0].kind);
    TEST_ASSERT_EQUAL(layz_event_pinch, event_log[1].kind);
    TEST_ASSERT_EQUAL(layz_event_pinch, event_log[2].kind);
    event_log_n = 0;

    // with no pinch node: two fingers scroll
    layz_node * const page = handler(0, 81, layz_events_scroll);
    page->width = fixed(100), page->height = fixed(100);
    page->clip = layz_clip_y;
    layz_node * const tall = node(1);
    tall->width = fixed(100), tall->height = fixed(500);
    layz_append_child(page, tall);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(page, 100, 100, &word_size));
    const layz_touch up[2] = { { 1, { 40, 40 }, layz_true }, { 2, { 60, 40 }, layz_true } };
    touch(api, page, two, 2, 0.016f);
    touch(api, page, up, 2, 0.016f);
    touch(api, page, NULL, 0, 0.016f);
    TEST_ASSERT_EQUAL(1, event_log_n);
    TEST_ASSERT_EQUAL(layz_event_scroll, event_log[0].kind);
    TEST_ASSERT_EQUAL_FLOAT(-10, event_log[0].delta.y);
}

static void test_wheel_momentum(void)
{
    layz_node * const page = handler(0, 90, layz_events_scroll);
    page->width = fixed(100), page->height = fixed(100);
    page->clip = layz_clip_y;
    layz_node * const tall = node(1);
    tall->width = fixed(100), tall->height = fixed(1000);
    layz_append_child(page, tall);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(page, 100, 100, &word_size));
    layz_api * const api = new_api(NULL);
    layz_options options = *layz_api_options(api);
    options.wheel_momentum = layz_true;
    layz_api_set_options(api, &options);
    event_log_n = 0;

    // a step of 30, spread over frames: about 30 in all
    wheel(api, page, 50, 50, -30);
    float total = 0.0f;
    int frames = 0;
    for (; frames < 200; frames++)
    {
        for (int i = 0; i < event_log_n; i++) total += event_log[i].delta.y;
        const int told = event_log_n;
        event_log_n = 0;
        if (frames > 0 && told == 0) break;
        pointer(api, page, 50, 50, 0);
    }
    TEST_ASSERT_TRUE(frames > 3);
    TEST_ASSERT_TRUE(total < -20.0f && total >= -30.5f);
}

// the counts, from the log's handler, kept by a second handler
static layz_u32 last_clicks[8];
static int last_clicks_n;
static void count_clicks(layz_node * const n, void * const userdata, const layz_event * const e)
{
    log_event(n, userdata, e);
    if (e->kind == layz_event_click || e->kind == layz_event_tap) last_clicks[last_clicks_n++] = e->clicks;
}
static const layz_node_vtable counting_kind = { .kind = 3, .handle_event = count_clicks };

static void test_double_click(void)
{
    layz_node * const root = node(0);
    layz_node_init(root, &counting_kind);
    root->id = 101;
    root->events = layz_events_click | layz_events_tap;
    root->width = fixed(100), root->height = fixed(100);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 100, 100, &word_size));
    layz_api * const api = new_api(NULL);
    last_clicks_n = 0;
    for (int i = 0; i < 3; i++)
    {
        pointer(api, root, 10, 10, layz_button_left);
        pointer(api, root, 11, 10, 0);
    }
    // too slow, then too far
    input(api, root, (layz_input){ .mouse = { 10, 10 } }, 1.0f);
    pointer(api, root, 10, 10, layz_button_left);
    pointer(api, root, 10, 10, 0);
    pointer(api, root, 60, 60, layz_button_left);
    pointer(api, root, 60, 60, 0);
    // taps count apart from clicks
    const layz_touch at[1] = { { 1, { 60, 60 }, layz_true } };
    touch(api, root, at, 1, 0.016f);
    touch(api, root, NULL, 0, 0.016f);
    touch(api, root, at, 1, 0.016f);
    touch(api, root, NULL, 0, 0.016f);
    const layz_u32 expected[7] = { 1, 2, 3, 1, 1, 1, 2 };
    TEST_ASSERT_EQUAL(7, last_clicks_n);
    for (int i = 0; i < 7; i++) TEST_ASSERT_EQUAL(expected[i], last_clicks[i]);
    event_log_n = 0;
}

static void keys(layz_api * const api, layz_node * const root, const layz_key * const k, const layz_u32 n)
{
    input(api, root, (layz_input){ .mouse = { -100, -100 }, .keys = k, .keys_n = n }, 0.016f);
}

static void test_focus_and_keys(void)
{
    // a form (110, keys) of fields a, b, c (111-113, focusable, keys); b
    // stops keys (a text area keeping Tab)
    layz_node * const root = handler(0, 110, layz_events_key);
    root->width = fixed(300), root->height = fixed(100);
    layz_node * const a = handler(1, 111, layz_events_focus | layz_events_key);
    layz_node * const b = handler(2, 112, layz_events_focus | layz_events_key | layz_events_key_stop);
    layz_node * const c = handler(3, 113, layz_events_focus | layz_events_key);
    a->width = b->width = c->width = fixed(100);
    a->height = b->height = c->height = fixed(100);
    layz_append_child(root, a);
    layz_append_child(root, b);
    layz_append_child(root, c);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 300, 100, &word_size));
    layz_api * const api = new_api(NULL);
    event_log_n = 0;

    // a press focuses a; Tab: to b (a blurred)
    pointer(api, root, 50, 50, layz_button_left);
    pointer(api, root, 50, 50, 0);
    TEST_ASSERT_EQUAL(111, layz_focused(api));
    event_log_n = 0;
    const layz_key tab = { LAYZ_KEY_TAB, 0, layz_key_press, '\t' };
    keys(api, root, &tab, 1);
    TEST_ASSERT_EQUAL(112, layz_focused(api));
    const layz_u32 to_b[4][2] = {
        { 111, layz_event_key }, { 110, layz_event_key }, { 111, layz_event_blur }, { 112, layz_event_focus },
    };
    expect_kinds(4, to_b);

    // b keeps Tab: told, focus stays
    keys(api, root, &tab, 1);
    TEST_ASSERT_EQUAL(112, layz_focused(api));
    const layz_u32 kept[1][2] = { { 112, layz_event_key } };
    expect_kinds(1, kept);

    // from c, Tab wraps to a, Shift+Tab back to c
    layz_focus(api, root, 113, &word_size);
    event_log_n = 0;
    keys(api, root, &tab, 1);
    TEST_ASSERT_EQUAL(111, layz_focused(api));
    const layz_key back = { LAYZ_KEY_TAB, LAYZ_MOD_SHIFT, layz_key_press, 0 };
    keys(api, root, &back, 1);
    TEST_ASSERT_EQUAL(113, layz_focused(api));
    event_log_n = 0;

    // a press on nothing focusable: focus goes
    a->events = layz_events_key;
    root->events = layz_events_none;
    pointer(api, root, 250, 50, layz_button_left);
    pointer(api, root, 250, 50, 0);
    pointer(api, root, 50, 50, layz_button_left);
    pointer(api, root, 50, 50, 0);
    TEST_ASSERT_EQUAL(0, layz_focused(api));
    event_log_n = 0;

    // a focused node gone from the tree: no focus
    layz_focus(api, root, 113, &word_size);
    layz_remove(c);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 300, 100, &word_size));
    pointer(api, root, -1, -1, 0);
    TEST_ASSERT_EQUAL(0, layz_focused(api));
    event_log_n = 0;
}

static void test_scroll_into_view(void)
{
    // a page (120) of a list (121) of 10 rows of 30; row 8 at 240
    layz_node * const page = handler(0, 120, layz_events_scroll);
    page->width = fixed(100), page->height = fixed(100);
    page->clip = layz_clip_y;
    page->direction = layz_direction_column;
    layz_node * const list = handler(1, 121, layz_events_scroll);
    list->width = fixed(100), list->height = fixed(60);
    list->clip = layz_clip_y;
    list->direction = layz_direction_column;
    layz_node * const spacer = node(2);
    spacer->width = fixed(100), spacer->height = fixed(200);
    layz_append_child(page, spacer);
    layz_append_child(page, list);
    for (int i = 0; i < 10; i++)
    {
        layz_node * const row = node(3 + i);
        row->width = fixed(100), row->height = fixed(30);
        layz_append_child(list, row);
    }
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(page, 100, 100, &word_size));
    event_log_n = 0;
    // row 8 (list y 240-270, at 440 on the page): the list by -210 (to show
    // it at its bottom), then the page by -160 (the list's bottom, 260, in)
    layz_scroll_into_view(&nodes[3 + 8], &word_size);
    TEST_ASSERT_EQUAL(2, event_log_n);
    TEST_ASSERT_EQUAL(121, event_log[0].id);
    TEST_ASSERT_EQUAL_FLOAT(-210, event_log[0].delta.y);
    TEST_ASSERT_EQUAL(120, event_log[1].id);
    TEST_ASSERT_EQUAL_FLOAT(-160, event_log[1].delta.y);
    event_log_n = 0;
}

static void test_api_options(void)
{
    // defaults, and the size growing with the capacities
    layz_size small = 0, big = 0;
    layz_options options = { .max_touches = 2, .max_chain = 2 };
    TEST_ASSERT_EQUAL(layz_alloc, layz_api_init(NULL, &options, 0, NULL, &small));
    options.max_touches = 20;
    TEST_ASSERT_EQUAL(layz_alloc, layz_api_init(NULL, &options, 0, NULL, &big));
    TEST_ASSERT_TRUE(big > small);
    layz_api * const api = new_api(NULL);
    const layz_options * const o = layz_api_options(api);
    TEST_ASSERT_EQUAL_FLOAT(8, o->slop);
    TEST_ASSERT_EQUAL(16, o->max_chain);
    TEST_ASSERT_EQUAL(10, o->max_touches);
    // settings change, capacities don't
    layz_options changed = *o;
    changed.slop = 3;
    changed.max_chain = 99;
    layz_api_set_options(api, &changed);
    TEST_ASSERT_EQUAL_FLOAT(3, layz_api_options(api)->slop);
    TEST_ASSERT_EQUAL(16, layz_api_options(api)->max_chain);

    // a chain of 1: a click told to the innermost handler alone
    layz_node * const root = handler(0, 130, layz_events_click);
    root->width = fixed(100), root->height = fixed(100);
    layz_node * const inner = handler(1, 131, layz_events_click);
    inner->width = fixed(50), inner->height = fixed(50);
    layz_append_child(root, inner);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 100, 100, &word_size));
    const layz_options one = { .max_chain = 1 };
    layz_api * const narrow = new_api(&one);
    event_log_n = 0;
    pointer(narrow, root, 10, 10, layz_button_left);
    pointer(narrow, root, 10, 10, 0);
    const layz_u32 alone[3][2] = { { 131, layz_event_press }, { 131, layz_event_release }, { 131, layz_event_click } };
    expect_kinds(3, alone);
}

static void test_grow_weights(void)
{
    layz_node * const root = node(0);
    root->width = fixed(120), root->height = fixed(10);
    layz_node * const a = node(1);
    layz_node * const b = node(2);
    layz_node * const c = node(3);
    // a: a grow (1); b: a fit growing at 2; c: fixed
    a->width = grow();
    b->grow = 2;
    c->width = fixed(30);
    layz_append_child(root, a);
    layz_append_child(root, b);
    layz_append_child(root, c);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    check_box(a, 0, 0, 30, 0);
    check_box(b, 30, 0, 60, 0);
    check_box(c, 90, 0, 30, 0);
    // b's max: the rest to a
    b->width.max = 40;
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    check_box(a, 0, 0, 50, 0);
    check_box(b, 50, 0, 40, 0);
    // a grow across its parent's flow: no weighting (it grows to fill)
    root->direction = layz_direction_column;
    root->height = fixed(100);
    a->height = fixed(10), b->height = (layz_sizing){ 0 };
    b->width.max = 0;
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    TEST_ASSERT_EQUAL_FLOAT(120, a->layz__.size[0]);
    // (b grows down the column, a fit across it)
    TEST_ASSERT_EQUAL_FLOAT(90, b->layz__.size[1]);
    TEST_ASSERT_EQUAL_FLOAT(0, b->layz__.size[0]);
    b->grow = -1;
    TEST_ASSERT_EQUAL(layz_error, layz_layout(root, 500, 500, &word_size));
}

static void test_no_shrink(void)
{
    layz_node * const root = node(0);
    root->width = fixed(80), root->height = fixed(10);
    // two texts, 60 wide (10 at the narrowest): 40 too wide
    layz_node * const a = &nodes[1];
    layz_node * const b = &nodes[2];
    layz_node_init(a, &text_kind);
    layz_node_init(b, &text_kind);
    layz_append_child(root, a);
    layz_append_child(root, b);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    TEST_ASSERT_EQUAL_FLOAT(40, a->layz__.size[0]);
    TEST_ASSERT_EQUAL_FLOAT(40, b->layz__.size[0]);
    a->no_shrink = 1;
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    TEST_ASSERT_EQUAL_FLOAT(60, a->layz__.size[0]);
    TEST_ASSERT_EQUAL_FLOAT(20, b->layz__.size[0]);
    // (across a column too)
    root->direction = layz_direction_column;
    root->height = fixed(100);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    TEST_ASSERT_EQUAL_FLOAT(60, a->layz__.size[0]);
    TEST_ASSERT_EQUAL_FLOAT(60, b->layz__.size[0]);
    root->width = fixed(30);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    TEST_ASSERT_EQUAL_FLOAT(60, a->layz__.size[0]);
    TEST_ASSERT_EQUAL_FLOAT(30, b->layz__.size[0]);
}

static void test_spread_and_align_self(void)
{
    layz_node * const root = node(0);
    root->width = fixed(100), root->height = fixed(40);
    layz_node * const a = node(1);
    layz_node * const b = node(2);
    layz_node * const c = node(3);
    a->width = fixed(10), a->height = fixed(10);
    b->width = fixed(10), b->height = fixed(10);
    c->width = fixed(20), c->height = fixed(10);
    layz_append_child(root, a);
    layz_append_child(root, b);
    layz_append_child(root, c);
    // 60 left over
    root->align_x = layz_align_space_between;
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    check_box(a, 0, 0, 10, 10);
    check_box(b, 40, 0, 10, 10);
    check_box(c, 80, 0, 20, 10);
    root->align_x = layz_align_space_around;
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    check_box(a, 10, 0, 10, 10);
    check_box(b, 40, 0, 10, 10);
    check_box(c, 70, 0, 20, 10);
    root->align_x = layz_align_space_evenly;
    root->gap = 4;
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    // (52 left over: 13 each, gaps too)
    check_box(a, 13, 0, 10, 10);
    check_box(b, 40, 0, 10, 10);
    check_box(c, 67, 0, 20, 10);
    // across: the root's, unless its own; a spread across is start
    root->align_y = layz_align_center;
    b->align_self = layz_self_end;
    c->align_self = layz_self_start;
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    TEST_ASSERT_EQUAL_FLOAT(15, a->bounds.min.y);
    TEST_ASSERT_EQUAL_FLOAT(30, b->bounds.min.y);
    TEST_ASSERT_EQUAL_FLOAT(0, c->bounds.min.y);
    root->align_y = layz_align_space_between;
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    TEST_ASSERT_EQUAL_FLOAT(0, a->bounds.min.y);
    // one child spread between: at the start
    layz_remove(b), layz_remove(c);
    root->align_x = layz_align_space_between;
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    TEST_ASSERT_EQUAL_FLOAT(0, a->bounds.min.x);
    root->align_x = 8;
    TEST_ASSERT_EQUAL(layz_error, layz_layout(root, 500, 500, &word_size));
}

static void test_wrap(void)
{
    layz_node * const root = node(0);
    root->width = fixed(100);
    root->wrap = 1;
    root->gap = 10, root->line_gap = 5;
    layz_node * const a = node(1);
    layz_node * const b = node(2);
    layz_node * const c = node(3);
    layz_node * const d = node(4);
    a->width = fixed(40), a->height = fixed(10);
    b->width = fixed(40), b->height = fixed(20);
    c->width = fixed(40), c->height = fixed(10);
    // d: the rest of its line, as tall as it
    d->width = grow(), d->height = grow();
    layz_append_child(root, a);
    layz_append_child(root, b);
    layz_append_child(root, c);
    layz_append_child(root, d);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    check_box(a, 0, 0, 40, 10);
    check_box(b, 50, 0, 40, 20);
    check_box(c, 0, 25, 40, 10);
    check_box(d, 50, 25, 50, 10);
    // its height: its lines'
    check_box(root, 0, 0, 100, 35);
    TEST_ASSERT_EQUAL_FLOAT(35, root->content_size.y);
    // across: in their line (a centered in the first's 20), lines centered
    root->height = fixed(55);
    root->align_y = layz_align_center;
    root->align_lines = layz_align_center;
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    check_box(a, 0, 15, 40, 10);
    check_box(b, 50, 10, 40, 20);
    check_box(c, 0, 35, 40, 10);
    root->align_lines = layz_align_space_between;
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    TEST_ASSERT_EQUAL_FLOAT(0, b->bounds.min.y);
    TEST_ASSERT_EQUAL_FLOAT(45, c->bounds.min.y);
    // each line spread along on its own
    root->align_y = layz_align_start;
    root->align_lines = layz_align_start;
    root->align_x = layz_align_end;
    layz_remove(d);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    check_box(a, 10, 0, 40, 10);
    check_box(c, 60, 25, 40, 10);
    // as narrow as its widest child: a fit wrap row's min
    root->width = (layz_sizing){ 0 };
    layz_node * const outer = node(5);
    outer->width = fixed(45);
    layz_append_child(outer, root);
    root->align_x = layz_align_start;
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(outer, 500, 500, &word_size));
    TEST_ASSERT_EQUAL_FLOAT(45, root->layz__.size[0]);
    check_box(b, 0, 15, 40, 20);
    check_box(c, 0, 40, 40, 10);

    // a column wraps by height, its lines side by side
    layz_node * const col = node(6);
    col->direction = layz_direction_column;
    col->height = fixed(50), col->width = fixed(100);
    col->wrap = 1, col->gap = 5, col->line_gap = 4;
    layz_node * const e = node(7);
    layz_node * const f = node(8);
    layz_node * const g = node(9);
    e->width = fixed(10), e->height = fixed(20);
    f->width = fixed(30), f->height = fixed(20);
    g->width = fixed(10), g->height = fixed(20);
    layz_append_child(col, e);
    layz_append_child(col, f);
    layz_append_child(col, g);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(col, 500, 500, &word_size));
    check_box(e, 0, 0, 10, 20);
    check_box(f, 0, 25, 30, 20);
    check_box(g, 34, 0, 10, 20);
    TEST_ASSERT_EQUAL_FLOAT(44, col->content_size.x);
    col->line_gap = -1;
    TEST_ASSERT_EQUAL(layz_error, layz_layout(col, 500, 500, &word_size));
}

static void test_grid(void)
{
    // columns: 50px, 1fr, 2fr; rows: 20px, then auto
    static const layz_track columns[] = {
        { layz_track_fixed, 50, 0, 0 }, { layz_track_fr, 1, 0, 0 }, { layz_track_fr, 2, 0, 0 },
    };
    static const layz_track rows[] = { { layz_track_fixed, 20, 0, 0 } };
    layz_track_size sizes[8];
    layz_grid grid = {
        .columns = columns, .columns_n = 3, .rows = rows, .rows_n = 1, .auto_row = { layz_track_auto, 0, 0, 0 }, .sizes = sizes, .sizes_cap = 8,
    };
    layz_node * const root = node(0);
    root->width = fixed(170);
    root->grid = &grid;
    root->mode = layz_layout_grid;
    root->gap = 10, root->line_gap = 4;
    layz_node * const a = node(1);
    layz_node * const b = node(2);
    layz_node * const c = node(3);
    layz_node * const d = node(4);
    layz_node * const e = node(5);
    a->width = fixed(10), a->height = fixed(10);
    // b: stretched in its cell
    b->width = grow(), b->height = grow();
    c->width = fixed(10), c->height = fixed(10);
    // d: two columns wide, 30 tall (the second row's)
    cell(d)->column_span = 2;
    d->width = grow(), d->height = fixed(30);
    // e: placed: the first column, row 2 (auto-placed d moves past it)
    cell(e)->column = 1, cell(e)->row = 2;
    e->width = fixed(5), e->height = fixed(5);
    layz_append_child(root, a);
    layz_append_child(root, b);
    layz_append_child(root, c);
    layz_append_child(root, d);
    layz_append_child(root, e);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    // 170 - 50 - 20 gaps = 100: 1fr 33.3, 2fr 66.7
    TEST_ASSERT_EQUAL_UINT32(3, grid.columns_used);
    TEST_ASSERT_EQUAL_UINT32(2, grid.rows_used);
    TEST_ASSERT_FLOAT_WITHIN(1e-3f, 100.0f / 3.0f, sizes[1].size);
    TEST_ASSERT_FLOAT_WITHIN(1e-3f, 200.0f / 3.0f, sizes[2].size);
    TEST_ASSERT_EQUAL_FLOAT(20, sizes[3].size);
    TEST_ASSERT_EQUAL_FLOAT(30, sizes[4].size);
    check_box(a, 0, 0, 10, 10);
    TEST_ASSERT_EQUAL_FLOAT(60, b->bounds.min.x);
    TEST_ASSERT_FLOAT_WITHIN(1e-3f, 100.0f / 3.0f, b->bounds.max.x - b->bounds.min.x);
    TEST_ASSERT_EQUAL_FLOAT(20, b->bounds.max.y);
    TEST_ASSERT_FLOAT_WITHIN(1e-3f, 60.0f + 100.0f / 3.0f + 10.0f, c->bounds.min.x);
    check_box(e, 0, 24, 5, 5);
    TEST_ASSERT_EQUAL_FLOAT(60, d->bounds.min.x);
    TEST_ASSERT_EQUAL_FLOAT(24, d->bounds.min.y);
    TEST_ASSERT_FLOAT_WITHIN(1e-3f, 110.0f, d->bounds.max.x - d->bounds.min.x);
    check_box(root, 0, 0, 170, 54);
    // centered in their cells
    root->align_x = root->align_y = layz_align_center;
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    check_box(a, 20, 5, 10, 10);
    check_box(e, 22.5f, 36.5f, 5, 5);
    // fr never under its content's narrowest: text in the 1fr (60 wide, 10
    // at the narrowest) and c (10) in the 2fr, in a grid too narrow for them
    // (10 left): both at their narrowest
    root->align_x = root->align_y = layz_align_start;
    layz_node * const t = &nodes[6];
    layz_node_init(t, &text_kind);
    layz_remove(b);
    layz_insert_after(a, t);
    root->width = fixed(80);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    TEST_ASSERT_EQUAL_FLOAT(10, sizes[1].size);
    TEST_ASSERT_EQUAL_FLOAT(10, sizes[2].size);
    root->width = fixed(130);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    // (60 left: 20 and 40)
    TEST_ASSERT_FLOAT_WITHIN(1e-3f, 20, sizes[1].size);
    TEST_ASSERT_FLOAT_WITHIN(1e-3f, 40, sizes[2].size);
    // a fit grid: its columns' content (fr as auto)
    root->width = (layz_sizing){ 0 };
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    TEST_ASSERT_EQUAL_FLOAT(50 + 60 + 10 + 20, root->layz__.size[0]);
    // too few sizes for its rows: an error
    grid.sizes_cap = 4;
    TEST_ASSERT_EQUAL(layz_error, layz_layout(root, 500, 500, &word_size));
    grid.sizes_cap = 8;
    grid.sizes = NULL;
    TEST_ASSERT_EQUAL(layz_error, layz_layout(root, 500, 500, &word_size));
}

static void test_stretch(void)
{
    layz_node * const root = node(0);
    root->width = fixed(100), root->height = fixed(50);
    root->align_y = layz_align_stretch;
    layz_node * const a = node(1);
    layz_node * const b = node(2);
    a->width = fixed(10);
    b->width = fixed(10);
    // (its own align: not stretched)
    b->align_self = layz_self_end;
    b->height = fixed(10);
    layz_node * const c = node(3);
    c->width = fixed(10);
    c->align_self = layz_self_center;
    layz_append_child(root, a);
    layz_append_child(root, b);
    layz_append_child(root, c);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    check_box(a, 0, 0, 10, 50);
    check_box(b, 10, 40, 10, 10);
    check_box(c, 20, 25, 10, 0);
}

static void test_grid_placement(void)
{
    // 3 explicit columns of 10, implicit ones 5
    static const layz_track columns[] = { { layz_track_fixed, 10, 0, 0 }, { layz_track_fixed, 10, 0, 0 }, { layz_track_fixed, 10, 0, 0 } };
    layz_track_size sizes[16];
    layz_grid grid = {
        .columns = columns, .columns_n = 3, .auto_row = { layz_track_fixed, 10, 0, 0 }, .auto_column = { layz_track_fixed, 5, 0, 0 },
        .sizes = sizes, .sizes_cap = 16,
    };
    layz_node * const root = node(0);
    root->grid = &grid;
    root->mode = layz_layout_grid;
    layz_node * const a = node(1);
    layz_node * const b = node(2);
    layz_node * const c = node(3);
    layz_node * const d = node(4);
    // a: 1 / -1 (all three); b: its end line -1, 1 wide: the third; c: column 5
    // (implicit: 4 and 5, 5 wide); d: auto
    cell(a)->column = 1, cell(a)->column_end = -1;
    a->width = grow();
    cell(b)->column_end = -1, cell(b)->row = 2;
    cell(c)->column = 5, cell(c)->row = 2;
    layz_append_child(root, a);
    layz_append_child(root, b);
    layz_append_child(root, c);
    layz_append_child(root, d);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    TEST_ASSERT_EQUAL_UINT32(5, grid.columns_used);
    TEST_ASSERT_EQUAL_FLOAT(5, sizes[3].size);
    TEST_ASSERT_EQUAL_FLOAT(0, a->bounds.min.x);
    TEST_ASSERT_EQUAL_FLOAT(30, a->bounds.max.x);
    TEST_ASSERT_EQUAL_FLOAT(20, b->bounds.min.x);
    TEST_ASSERT_EQUAL_FLOAT(10, b->bounds.min.y);
    TEST_ASSERT_EQUAL_FLOAT(35, c->bounds.min.x);
    // d: after a, in row 1 (its free columns 4)
    TEST_ASSERT_EQUAL_FLOAT(30, d->bounds.min.x);
    TEST_ASSERT_EQUAL_FLOAT(0, d->bounds.min.y);
    // sparse vs dense: e (3 wide) fits only in row 3; f (1 wide) then goes
    // after it, or (dense) into the first hole: row 1's fifth column
    layz_node * const e = node(5);
    layz_node * const f = node(6);
    cell(e)->column_span = 3;
    layz_append_child(root, e);
    layz_append_child(root, f);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    TEST_ASSERT_EQUAL_FLOAT(0, e->bounds.min.x);
    TEST_ASSERT_EQUAL_FLOAT(20, e->bounds.min.y);
    TEST_ASSERT_EQUAL_FLOAT(30, f->bounds.min.x);
    TEST_ASSERT_EQUAL_FLOAT(20, f->bounds.min.y);
    grid.dense = 1;
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    TEST_ASSERT_EQUAL_FLOAT(35, f->bounds.min.x);
    TEST_ASSERT_EQUAL_FLOAT(0, f->bounds.min.y);
}

static void test_grid_alignment(void)
{
    static const layz_track columns[] = { { layz_track_auto, 0, 0, 0 }, { layz_track_fixed, 20, 0, 0 } };
    layz_track_size sizes[4];
    layz_grid grid = { .columns = columns, .columns_n = 2, .auto_row = { layz_track_auto, 0, 0, 0 }, .sizes = sizes, .sizes_cap = 4 };
    layz_node * const root = node(0);
    root->width = fixed(100), root->height = fixed(50);
    root->grid = &grid;
    root->mode = layz_layout_grid;
    layz_node * const a = node(1);
    layz_node * const b = node(2);
    a->width = fixed(10), a->height = fixed(10);
    b->width = fixed(10), b->height = fixed(10);
    layz_append_child(root, a);
    layz_append_child(root, b);
    // tracks 10 + 20: 70 left; centered
    grid.align_columns = layz_align_center;
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    TEST_ASSERT_EQUAL_FLOAT(35, a->bounds.min.x);
    TEST_ASSERT_EQUAL_FLOAT(45, b->bounds.min.x);
    grid.align_columns = layz_align_space_between;
    grid.align_rows = layz_align_end;
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    TEST_ASSERT_EQUAL_FLOAT(80, b->bounds.min.x);
    TEST_ASSERT_EQUAL_FLOAT(40, b->bounds.min.y);
    // stretch: the auto column takes the room
    grid.align_columns = layz_align_stretch;
    grid.align_rows = layz_align_start;
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    TEST_ASSERT_EQUAL_FLOAT(80, sizes[0].size);
    // justify_self in its cell
    root->align_x = layz_align_stretch;
    a->width = (layz_sizing){ 0 };
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    TEST_ASSERT_EQUAL_FLOAT(80, a->bounds.max.x - a->bounds.min.x);
    cell(a)->justify_self = layz_self_end;
    a->width = fixed(10);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    TEST_ASSERT_EQUAL_FLOAT(70, a->bounds.min.x);
}

static void test_basis(void)
{
    layz_node * const root = node(0);
    root->width = fixed(100), root->height = fixed(10);
    layz_node * const a = &nodes[1];
    layz_node * const b = &nodes[2];
    layz_node_init(a, &text_kind);
    layz_node_init(b, &text_kind);
    // texts (60 natural) growing from a basis of 0: the room by weight
    a->grow = 1, b->grow = 3;
    a->basis = fixed(0), b->basis = fixed(0);
    layz_append_child(root, a);
    layz_append_child(root, b);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    TEST_ASSERT_EQUAL_FLOAT(25, a->layz__.size[0]);
    TEST_ASSERT_EQUAL_FLOAT(75, b->layz__.size[0]);
    // a percent basis (of the content), not past its narrowest
    a->grow = b->grow = 0;
    a->basis = (layz_sizing){ .kind = layz_sizing_percent, .value = 0.3f };
    b->basis = (layz_sizing){ .kind = layz_sizing_percent, .value = 0.01f };
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    TEST_ASSERT_EQUAL_FLOAT(30, a->layz__.size[0]);
    TEST_ASSERT_EQUAL_FLOAT(10, b->layz__.size[0]);
    // wraps by it
    root->wrap = 1;
    a->basis = b->basis = fixed(60);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    TEST_ASSERT_EQUAL_UINT32(1, b->layz__.line);
}

// text with its baseline 8 down its first line (10 a line)
static float words_baseline(const layz_node * const n, void * const userdata, const float width)
{
    (void)n, (void)userdata, (void)width;
    return 8.0f;
}

static const layz_node_vtable lined_kind = { .kind = 4, .measure_width = words_width, .measure_height = words_height, .measure_baseline = words_baseline };

static void test_baseline(void)
{
    layz_node * const root = node(0);
    root->width = fixed(300);
    root->align_y = layz_align_baseline;
    // a: text (baseline 8); b: text padded 12 above (baseline 20); c: a box
    // 30 tall (its bottom); d: centered, not lined up
    layz_node * const a = &nodes[1];
    layz_node * const b = &nodes[2];
    layz_node_init(a, &lined_kind);
    layz_node_init(b, &lined_kind);
    b->padding.top = 12;
    layz_node * const c = node(3);
    c->width = fixed(10), c->height = fixed(30);
    layz_node * const d = node(4);
    d->width = fixed(10), d->height = fixed(4);
    d->align_self = layz_self_center;
    layz_append_child(root, a);
    layz_append_child(root, b);
    layz_append_child(root, c);
    layz_append_child(root, d);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    // ascent 30 (c's): a at 22, b at 10, c at 0; height 30 + descent 2
    TEST_ASSERT_EQUAL_FLOAT(22, a->bounds.min.y);
    TEST_ASSERT_EQUAL_FLOAT(10, b->bounds.min.y);
    TEST_ASSERT_EQUAL_FLOAT(0, c->bounds.min.y);
    TEST_ASSERT_EQUAL_FLOAT(32, root->layz__.size[1]);
    TEST_ASSERT_EQUAL_FLOAT(14, d->bounds.min.y);
    // the row's baseline: its line's (30), for a row around it
    TEST_ASSERT_EQUAL_FLOAT(30, root->layz__.baseline);
    layz_node * const outer = node(5);
    outer->align_y = layz_align_baseline;
    layz_node * const e = &nodes[6];
    layz_node_init(e, &lined_kind);
    layz_append_child(outer, e);
    layz_append_child(outer, root);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(outer, 500, 500, &word_size));
    TEST_ASSERT_EQUAL_FLOAT(22, e->bounds.min.y);
    TEST_ASSERT_EQUAL_FLOAT(0, root->bounds.min.y);
    // its own, in a row aligned otherwise; wrapped lines each their own
    layz_remove(root);
    outer->align_y = layz_align_start;
    root->align_y = layz_align_start;
    a->align_self = layz_self_baseline;
    b->align_self = layz_self_baseline;
    root->wrap = 1;
    root->width = fixed(70);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    // a and b in lines of their own (60 each): each at its line's top
    TEST_ASSERT_EQUAL_FLOAT(0, a->bounds.min.y);
    TEST_ASSERT_EQUAL_FLOAT(10, b->bounds.min.y);
}

static void test_auto_fill(void)
{
    // repeat(auto-fill, 30px) after a 10px column, gaps 5
    static const layz_track columns[] = { { layz_track_fixed, 10, 0, 0 }, { layz_track_fixed, 30, 0, 0 } };
    layz_track_size sizes[32];
    layz_grid grid = {
        .columns = columns, .columns_n = 2, .auto_row = { layz_track_fixed, 10, 0, 0 }, .sizes = sizes, .sizes_cap = 32,
        .repeat_at = 1, .repeat_n = 1,
    };
    layz_node * const root = node(0);
    root->width = fixed(120);
    root->gap = 5;
    root->grid = &grid;
    root->mode = layz_layout_grid;
    layz_node * const a = node(1);
    layz_node * const b = node(2);
    layz_append_child(root, a);
    layz_append_child(root, b);
    // 10 + k 30s and k gaps of 5 in 120: k = 3
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    TEST_ASSERT_EQUAL_UINT32(3, grid.repeats);
    TEST_ASSERT_EQUAL_UINT32(4, grid.columns_used);
    TEST_ASSERT_EQUAL_FLOAT(15, b->bounds.min.x);
    // at most 2
    grid.repeat_max = 2;
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    TEST_ASSERT_EQUAL_UINT32(3, grid.columns_used);
    // auto-fit: minmax(30px, 1fr): 3 repeats; those nothing's in collapse
    // (their gaps too), the one with b taking the room (120 - 10 - 5)
    static const layz_track fit_columns[] = { { layz_track_fixed, 10, 0, 0 }, { layz_track_fr, 1, 30, 0 } };
    grid.columns = fit_columns;
    grid.repeat_max = 0;
    grid.repeat_fit = 1;
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    TEST_ASSERT_EQUAL_UINT32(3, grid.repeats);
    TEST_ASSERT_TRUE(sizes[3].layz__collapsed);
    TEST_ASSERT_EQUAL_FLOAT(0, sizes[3].size);
    // (a in the 10px column, b in the first repeat)
    TEST_ASSERT_TRUE(sizes[2].layz__collapsed);
    TEST_ASSERT_EQUAL_FLOAT(105, sizes[1].size);
    TEST_ASSERT_EQUAL_FLOAT(15, b->bounds.min.x);
    grid.repeat_n = 3;
    TEST_ASSERT_EQUAL(layz_error, layz_layout(root, 500, 500, &word_size));
}

static void test_wrap_column_width(void)
{
    // a column 50 tall wrapping texts (10 tall, 60 wide) and a box (30
    // tall): lines a, b, c+... side by side
    layz_node * const root = node(0);
    root->direction = layz_direction_column;
    root->wrap = 1;
    root->height = fixed(50);
    root->gap = 5, root->line_gap = 4;
    layz_node * const a = node(1);
    a->width = fixed(20), a->height = fixed(30);
    layz_node * const b = &nodes[2];
    layz_node_init(b, &text_kind);
    layz_node * const c = node(3);
    c->width = fixed(15), c->height = fixed(30);
    layz_append_child(root, a);
    layz_append_child(root, b);
    layz_append_child(root, c);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    // a + b (30 + 5 + 10 = 45): 60 wide; c: 15; a gap of 4
    TEST_ASSERT_EQUAL_FLOAT(79, root->layz__.size[0]);
    TEST_ASSERT_EQUAL_FLOAT(64, c->bounds.min.x);
    // no height: as before, a single column's width
    root->height = (layz_sizing){ 0 };
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    TEST_ASSERT_EQUAL_FLOAT(60, root->layz__.size[0]);
}

static void test_row_repeats_and_definite(void)
{
    // rows: repeat(auto-fill, 20px) in 100 (gap 5): 4
    static const layz_track rows[] = { { layz_track_fixed, 20, 0, 0 } };
    layz_track_size sizes[32];
    layz_grid grid = {
        .rows = rows, .rows_n = 1, .auto_row = { layz_track_fixed, 7, 0, 0 }, .sizes = sizes, .sizes_cap = 32,
        .row_repeat_at = 0, .row_repeat_n = 1,
    };
    layz_node * const root = node(0);
    root->width = fixed(50), root->height = fixed(100);
    root->line_gap = 5;
    root->grid = &grid;
    root->mode = layz_layout_grid;
    layz_node * const a = node(1);
    // a: the last row (-2 / -1)
    cell(a)->row = -2, cell(a)->row_end = -1;
    layz_append_child(root, a);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    TEST_ASSERT_EQUAL_UINT32(4, grid.row_repeats);
    TEST_ASSERT_EQUAL_FLOAT(75, a->bounds.min.y);
    // auto-fit: the empty ones collapse
    grid.row_repeat_fit = 1;
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    TEST_ASSERT_EQUAL_FLOAT(0, a->bounds.min.y);
    root->grid = NULL;
    root->mode = layz_layout_flex;

    // a wrapping column 50% of a 100 tall parent: its lines by 50
    layz_node * const parent = node(2);
    parent->height = fixed(100);
    layz_node * const col = node(3);
    col->direction = layz_direction_column;
    col->wrap = 1;
    col->height = (layz_sizing){ .kind = layz_sizing_percent, .value = 0.5f };
    layz_append_child(parent, col);
    for (int i = 4; i < 7; i++)
    {
        layz_node * const k = node(i);
        k->width = fixed(10), k->height = fixed(20);
        layz_append_child(col, k);
    }
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(parent, 500, 500, &word_size));
    TEST_ASSERT_EQUAL_FLOAT(50, col->layz__.definite);
    // 2 a line: 2 lines, 20 wide
    TEST_ASSERT_EQUAL_FLOAT(20, col->layz__.size[0]);
    // and stretched across a row of a known height
    col->height = (layz_sizing){ 0 };
    parent->align_y = layz_align_stretch;
    parent->height = fixed(30);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(parent, 500, 500, &word_size));
    TEST_ASSERT_EQUAL_FLOAT(30, col->layz__.definite);
    TEST_ASSERT_EQUAL_FLOAT(30, col->layz__.size[0]);
}

static void test_grid_baseline(void)
{
    // (60 wide: the texts on a line each)
    static const layz_track columns[] = { { layz_track_fixed, 60, 0, 0 }, { layz_track_fixed, 60, 0, 0 } };
    layz_track_size sizes[8];
    layz_grid grid = { .columns = columns, .columns_n = 2, .auto_row = { layz_track_auto, 0, 0, 0 }, .sizes = sizes, .sizes_cap = 8 };
    layz_node * const root = node(0);
    root->grid = &grid;
    root->mode = layz_layout_grid;
    root->align_y = layz_align_baseline;
    // a: text (baseline 8, 10 tall); b: text padded 12 above (baseline 20)
    layz_node * const a = &nodes[1];
    layz_node * const b = &nodes[2];
    layz_node_init(a, &lined_kind);
    layz_node_init(b, &lined_kind);
    b->padding.top = 12;
    layz_append_child(root, a);
    layz_append_child(root, b);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    // ascent 20: a at 12; the row 20 + 2 (descents)
    TEST_ASSERT_EQUAL_FLOAT(12, a->bounds.min.y);
    TEST_ASSERT_EQUAL_FLOAT(0, b->bounds.min.y);
    TEST_ASSERT_EQUAL_FLOAT(22, sizes[2].size);
}

// anchor mode (UGUI's RectTransform): children at their anchors in the
// content box, stretched between them (plus their offsets, in their
// limits) or their own size at their pivot; wrapped text in a stretched
// column; a stretched height known to its children; the extent scrolled;
// hit in tree order (the last on top)
static void test_anchor(void)
{
    layz_node * const root = node(0);
    root->width = fixed(200), root->height = fixed(100);
    root->padding = (layz_padding){ 10, 10, 10, 10 };
    root->mode = layz_layout_anchor;
    // (content: 180 by 80 at 10, 10)
    layz_node * const a = node(1);
    layz_rect * const a_rect = rect(a);
    a_rect->anchor_max = (layz_point){ 1, 1 };
    a_rect->offset_min = (layz_point){ 5, 5 }, a_rect->offset_max = (layz_point){ -5, -5 };
    layz_node * const b = node(2);
    layz_rect * const b_rect = rect(b);
    b_rect->anchor_min = b_rect->anchor_max = (layz_point){ 1, 0 };
    b_rect->pivot = (layz_point){ 1, 0 };
    b->width = fixed(30), b->height = fixed(20);
    b_rect->offset_min = (layz_point){ -4, 6 };
    layz_node * const c = node(3);
    layz_rect * const c_rect = rect(c);
    c_rect->anchor_min = c_rect->anchor_max = c_rect->pivot = (layz_point){ 0.5f, 0.5f };
    c->width = fixed(40), c->height = fixed(10);
    layz_node * const d = node(4);
    layz_rect * const d_rect = rect(d);
    d_rect->anchor_min = (layz_point){ 0.25f, 1 }, d_rect->anchor_max = (layz_point){ 0.75f, 1 };
    d_rect->pivot = (layz_point){ 0, 1 };
    d_rect->offset_min = (layz_point){ -2, -3 }, d_rect->offset_max = (layz_point){ 2, 0 };
    d->height = fixed(12);
    layz_node * const e = node(5);
    layz_node_init(e, &text_kind);
    layz_node * const f = node(6);
    layz_rect * const f_rect = rect(f);
    f->direction = layz_direction_column;
    f_rect->anchor_max = (layz_point){ 0.25f, 0 };
    layz_node * const words = node(7);
    layz_node_init(words, &text_kind);
    layz_append_child(f, words);
    layz_node * const g = node(8);
    layz_rect * const g_rect = rect(g);
    g_rect->anchor_min = (layz_point){ 1, 0 }, g_rect->anchor_max = (layz_point){ 1, 1 };
    g_rect->pivot = (layz_point){ 1, 0 };
    g->width = fixed(10);
    layz_node * const half = node(9);
    half->width = fixed(4), half->height = (layz_sizing){ .kind = layz_sizing_percent, .value = 0.5f };
    layz_append_child(g, half);
    layz_node * const k = node(10);
    layz_rect * const k_rect = rect(k);
    k_rect->anchor_min = (layz_point){ 0, 1 }, k_rect->anchor_max = (layz_point){ 1, 1 };
    k_rect->pivot = (layz_point){ 0, 1 };
    k->width = (layz_sizing){ .kind = layz_sizing_fit, .max = 50 };
    k->height = fixed(5);
    layz_node * const kids[] = { a, b, c, d, e, f, g, k };
    for (int i = 0; i < 8; i++) layz_append_child(root, kids[i]);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    check_box(a, 15, 15, 170, 70);
    check_box(b, 156, 16, 30, 20);
    check_box(c, 80, 45, 40, 10);
    // (stretched across: 90 and its offsets' 4; at its bottom by its pivot)
    check_box(d, 53, 75, 94, 12);
    // (its own size: fit)
    check_box(e, 10, 10, 60, 10);
    // (45 wide: its text in two lines)
    check_box(f, 10, 10, 45, 20);
    check_box(words, 10, 10, 45, 20);
    check_box(g, 180, 10, 10, 80);
    check_box(half, 180, 10, 4, 40);
    TEST_ASSERT_EQUAL_FLOAT(80, g->layz__.definite);
    // (stretched, but no wider than its max)
    check_box(k, 10, 85, 50, 5);
    // its extent (g's right, a's and k's bottoms) and padding
    TEST_ASSERT_EQUAL_FLOAT(200, root->content_size.x);
    TEST_ASSERT_EQUAL_FLOAT(100, root->content_size.y);
    // the last child under a point on top; the deepest
    TEST_ASSERT_EQUAL_PTR(c, layz_hit(root, (layz_point){ 100, 50 }));
    TEST_ASSERT_EQUAL_PTR(a, layz_hit(root, (layz_point){ 100, 30 }));
    TEST_ASSERT_EQUAL_PTR(words, layz_hit(root, (layz_point){ 30, 25 }));
    // scrolled: all of them moved
    root->scroll = (layz_point){ -10, -5 };
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    check_box(b, 146, 11, 30, 20);
    check_box(d, 43, 70, 94, 12);
}

// anchor and flex nest: an anchor node in a row (its fit its padding's, its
// children's no part of it; grown, they stretch with it) and a row in it
static void test_anchor_nested(void)
{
    layz_node * const root = node(0);
    root->width = fixed(300), root->height = fixed(100);
    layz_node * const side = node(1);
    side->width = fixed(50), side->height = fixed(50);
    layz_node * const panel = node(2);
    panel->mode = layz_layout_anchor;
    panel->padding = (layz_padding){ 3, 3, 3, 3 };
    layz_node * const fill = node(3);
    layz_rect * const fill_rect = rect(fill);
    fill_rect->anchor_max = (layz_point){ 1, 1 };
    fill_rect->offset_max = (layz_point){ 20, 10 };
    layz_node * const row = node(4);
    layz_rect * const row_rect = rect(row);
    row_rect->anchor_min = row_rect->anchor_max = (layz_point){ 0, 0 };
    row_rect->offset_min = (layz_point){ 1, 2 };
    layz_node * const x = node(5);
    layz_node * const y = node(6);
    x->width = fixed(7), x->height = fixed(4);
    y->width = fixed(9), y->height = fixed(6);
    layz_append_child(row, x);
    layz_append_child(row, y);
    layz_append_child(root, side);
    layz_append_child(root, panel);
    layz_append_child(panel, fill);
    layz_append_child(panel, row);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    check_box(panel, 50, 0, 6, 6);
    check_box(fill, 53, 3, 20, 10);
    TEST_ASSERT_EQUAL_FLOAT(26, panel->content_size.x);
    // (a row of its own: its children in it)
    check_box(row, 54, 5, 16, 6);
    check_box(x, 54, 5, 7, 4);
    check_box(y, 61, 5, 9, 6);
    // grown: its stretched child with it
    panel->grow = 1;
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 500, 500, &word_size));
    check_box(panel, 50, 0, 250, 6);
    check_box(fill, 53, 3, 264, 10);
}

// a mode that's not one, a grid's tracks without its mode (or its mode
// without them), a rect's anchor or offset not a number: layz_error; a
// rect in a row: not read
static void test_anchor_safety(void)
{
    layz_grid grid = { 0 };
    layz_track_size sizes[4];
    grid.sizes = sizes, grid.sizes_cap = 4;
    layz_node * const root = node(0);
    root->mode = 3;
    TEST_ASSERT_EQUAL(layz_error, layz_layout(root, 10, 10, &word_size));
    node(0)->grid = &grid;
    TEST_ASSERT_EQUAL(layz_error, layz_layout(&nodes[0], 10, 10, &word_size));
    nodes[0].mode = layz_layout_grid;
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(&nodes[0], 10, 10, &word_size));
    node(0)->mode = layz_layout_grid;
    TEST_ASSERT_EQUAL(layz_error, layz_layout(&nodes[0], 10, 10, &word_size));
    layz_node * const parent = node(0);
    parent->mode = layz_layout_anchor;
    layz_node * const child = node(1);
    layz_rect * const child_rect = rect(child);
    layz_append_child(parent, child);
    child_rect->anchor_max.x = NAN;
    TEST_ASSERT_EQUAL(layz_error, layz_layout(parent, 10, 10, &word_size));
    child_rect->anchor_max.x = 1;
    child_rect->offset_min.y = -INFINITY;
    TEST_ASSERT_EQUAL(layz_error, layz_layout(parent, 10, 10, &word_size));
    child_rect->offset_min.y = -4;
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(parent, 10, 10, &word_size));
    // a rect in a row: not read (flexed)
    parent->mode = layz_layout_flex;
    child->width = fixed(2), child->height = fixed(3);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(parent, 10, 10, &word_size));
    check_box(child, 0, 0, 2, 3);
}

// (a transform: rotation about z, by degrees; a scale; rotation about y)
static void rotate_z(layz_node * const n, const float degrees)
{
    const float r = degrees * 3.14159265f / 180.0f, c = cosf(r), s = sinf(r);
    const float m[16] = { c, s, 0, 0, -s, c, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
    memcpy(tf(n)->matrix, m, sizeof(m));
    tf(n)->transformed = true;
}
static void scale_by(layz_node * const n, const float k)
{
    const float m[16] = { k, 0, 0, 0, 0, k, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
    memcpy(tf(n)->matrix, m, sizeof(m));
    tf(n)->transformed = true;
}
static void rotate_y(layz_node * const n, const float degrees)
{
    const float r = degrees * 3.14159265f / 180.0f, c = cosf(r), s = sinf(r);
    const float m[16] = { c, 0, -s, 0, 0, 1, 0, 0, s, 0, c, 0, 0, 0, 0, 1 };
    memcpy(tf(n)->matrix, m, sizeof(m));
    tf(n)->transformed = true;
}

static void check_point(const layz_point p, const float x, const float y)
{
    TEST_ASSERT_FLOAT_WITHIN(0.01f, x, p.x);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, y, p.y);
}

// transforms (drawing and input, not layout): a box turned about its
// center, where it's hit and seen (its layout the same); scaled about its
// top left, a child under it carried along; turned in its parent's
// perspective (narrower, its center where it was); its clip turned with it
static void test_transforms(void)
{
    layz_node * const root = node(0);
    root->width = fixed(200), root->height = fixed(200);
    root->mode = layz_layout_anchor;
    layz_node * const box = node(1);
    rect(box)->offset_min = (layz_point){ 10, 10 };
    box->width = fixed(40), box->height = fixed(20);
    // (anchored: about its pivot, its top left, unless its origin's set)
    tf(box)->origin = (layz_point){ 0.5f, 0.5f }, tf(box)->origin_set = true;
    rotate_z(box, 90);
    layz_append_child(root, box);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 200, 200, &word_size));
    check_box(box, 10, 10, 40, 20);
    // (turned about (30, 20): 20 wide, 40 tall)
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 20, box->visible.min.x);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 0, box->visible.min.y);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 40, box->visible.max.x);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 40, box->visible.max.y);
    TEST_ASSERT_TRUE(layz_world(box, NULL));
    TEST_ASSERT_FALSE(layz_world(root, NULL));
    TEST_ASSERT_EQUAL_PTR(box, layz_hit(root, (layz_point){ 30, 5 }));
    TEST_ASSERT_EQUAL_PTR(root, layz_hit(root, (layz_point){ 12, 20 }));
    layz_point at;
    TEST_ASSERT_TRUE(layz_to_local(box, (layz_point){ 30, 5 }, &at));
    check_point(at, 15, 20);
    TEST_ASSERT_TRUE(layz_to_screen(box, (layz_point){ 15, 20 }, &at));
    check_point(at, 30, 5);
    // anchored, about its pivot: its top left
    tf(box)->origin_set = false;
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 200, 200, &word_size));
    TEST_ASSERT_TRUE(layz_to_screen(box, (layz_point){ 50, 10 }, &at));
    check_point(at, 10, 50);

    // scaled by 2 about its top left: its child (at 5, 5 in it) with it
    layz_node * const big = node(2);
    rect(big)->offset_min = (layz_point){ 100, 100 };
    big->width = fixed(20), big->height = fixed(20);
    big->padding = (layz_padding){ 5, 5, 5, 5 };
    tf(big)->origin = (layz_point){ 0, 0 }, tf(big)->origin_set = true;
    scale_by(big, 2);
    layz_node * const small = node(3);
    small->width = fixed(4), small->height = fixed(4);
    layz_append_child(big, small);
    layz_append_child(root, big);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 200, 200, &word_size));
    check_box(small, 105, 105, 4, 4);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 110, small->visible.min.x);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 118, small->visible.max.x);
    TEST_ASSERT_EQUAL_PTR(small, layz_hit(root, (layz_point){ 115, 115 }));
    TEST_ASSERT_EQUAL_PTR(big, layz_hit(root, (layz_point){ 135, 135 }));

    // turned 60 degrees about y in its parent's 500-pixel perspective: its
    // center where it was, narrower (about half), taller at its near edge
    layz_node * const stage = node(4);
    stage->width = fixed(200), stage->height = fixed(200);
    tf(stage)->perspective = 500;
    stage->align_x = stage->align_y = layz_align_center;
    layz_node * const card = node(5);
    card->width = fixed(100), card->height = fixed(60);
    rotate_y(card, 60);
    layz_append_child(stage, card);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(stage, 200, 200, &word_size));
    check_box(card, 50, 70, 100, 60);
    TEST_ASSERT_TRUE(layz_to_screen(card, (layz_point){ 100, 100 }, &at));
    check_point(at, 100, 100);
    const float wide = card->visible.max.x - card->visible.min.x;
    TEST_ASSERT_TRUE(wide > 40 && wide < 60);
    TEST_ASSERT_TRUE(card->visible.max.y - card->visible.min.y > 60.5f);
    TEST_ASSERT_EQUAL_PTR(card, layz_hit(stage, (layz_point){ 100, 100 }));
    TEST_ASSERT_EQUAL_PTR(stage, layz_hit(stage, (layz_point){ 60, 100 }));
    TEST_ASSERT_TRUE(layz_to_local(card, (layz_point){ 100, 100 }, &at));
    check_point(at, 100, 100);

    // a clip turned half round: its child's overflow (cut off at its right)
    // on the left now, and still cut off
    layz_node * const view = node(6);
    view->width = fixed(100), view->height = fixed(100);
    view->clip = layz_clip_x | layz_clip_y;
    view->clip_fits = true;
    rotate_z(view, 180);
    layz_node * const wide_child = node(7);
    wide_child->width = fixed(150), wide_child->height = fixed(10);
    wide_child->no_shrink = true;
    layz_append_child(view, wide_child);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(view, 300, 300, &word_size));
    // (the child's 0..150 x 0..10, turned about (50, 50): 100..-50 x 100..90)
    TEST_ASSERT_EQUAL_PTR(wide_child, layz_hit(view, (layz_point){ 20, 95 }));
    TEST_ASSERT_NULL(layz_hit(view, (layz_point){ -20, 95 }));
}

// seen from behind: turned half round about y (a mirror isn't; two half
// turns aren't); a transform changed after a layout, placed again alone
static void test_backface_and_placing_again(void)
{
    layz_node * const root = node(0);
    root->width = fixed(200), root->height = fixed(200);
    layz_node * const a = node(1);
    a->width = fixed(50), a->height = fixed(50);
    rotate_y(a, 180);
    layz_node * const inner = node(2);
    inner->width = fixed(20), inner->height = fixed(20);
    rotate_y(inner, 180);
    layz_node * const plain = node(3);
    plain->width = fixed(10), plain->height = fixed(10);
    layz_append_child(a, inner);
    layz_append_child(a, plain);
    layz_node * const mirror = node(4);
    mirror->width = fixed(50), mirror->height = fixed(50);
    scale_by(mirror, 1);
    tf(mirror)->matrix[0] = -1;
    layz_append_child(root, a);
    layz_append_child(root, mirror);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 200, 200, &word_size));
    TEST_ASSERT_TRUE(layz_backface(a));
    TEST_ASSERT_FALSE(layz_backface(inner));
    TEST_ASSERT_TRUE(layz_backface(plain));
    TEST_ASSERT_FALSE(layz_backface(mirror));
    TEST_ASSERT_FALSE(layz_backface(root));
    // (turned a quarter: its world again, its layout as it was)
    const layz_bounds before = a->bounds;
    rotate_z(mirror, 90);
    tf(mirror)->origin = (layz_point){ 0, 0 }, tf(mirror)->origin_set = true;
    TEST_ASSERT_EQUAL(layz_ok, layz_place_transforms(root, 200, 200));
    layz_point at;
    TEST_ASSERT_TRUE(layz_to_screen(mirror, (layz_point){ 60, 0 }, &at));
    check_point(at, 50, 10);
    TEST_ASSERT_EQUAL_FLOAT(before.min.x, a->bounds.min.x);
}

// a transformed node's events in its layout space: its position, its
// press's, and a drag's move
static layz_point heard_at, heard_origin, heard_delta;
static void hear(layz_node * const n, void * const userdata, const layz_event * const e)
{
    (void)n, (void)userdata;
    heard_at = e->position, heard_origin = e->origin, heard_delta = e->delta;
}
static const layz_node_vtable hearing_kind = { .kind = 5, .handle_event = hear };

static void test_transformed_events(void)
{
    layz_node * const root = node(0);
    root->width = fixed(200), root->height = fixed(200);
    layz_node * const pad = node(1);
    layz_node_init(pad, &hearing_kind);
    pad->id = 1;
    pad->events = layz_events_click | layz_events_drag;
    pad->width = fixed(100), pad->height = fixed(100);
    // (scaled by 2 about its top left: a screen pixel half of its)
    tf(pad)->origin_set = true;
    scale_by(pad, 2);
    layz_append_child(root, pad);
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 200, 200, &word_size));
    layz_api * const api = new_api(NULL);
    pointer(api, root, 40, 60, layz_button_left);
    check_point(heard_at, 20, 30);
    pointer(api, root, 80, 60, layz_button_left);
    check_point(heard_at, 40, 30);
    check_point(heard_origin, 20, 30);
    check_point(heard_delta, 20, 0);
}

// a transform or perspective not numbers, a perspective negative: layz_error
static void test_transform_safety(void)
{
    layz_node * const root = node(0);
    tf(root)->transformed = true;
    tf(root)->matrix[0] = tf(root)->matrix[5] = tf(root)->matrix[10] = tf(root)->matrix[15] = 1;
    TEST_ASSERT_EQUAL(layz_ok, layz_layout(root, 10, 10, &word_size));
    tf(root)->matrix[3] = NAN;
    TEST_ASSERT_EQUAL(layz_error, layz_layout(root, 10, 10, &word_size));
    tf(root)->matrix[3] = 0;
    tf(root)->perspective = -1;
    TEST_ASSERT_EQUAL(layz_error, layz_layout(root, 10, 10, &word_size));
    tf(root)->perspective = 0;
    tf(root)->origin.x = INFINITY;
    TEST_ASSERT_EQUAL(layz_error, layz_layout(root, 10, 10, &word_size));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_row_fits_its_children);
    RUN_TEST(test_column_and_alignment);
    RUN_TEST(test_grow_shares_room_and_respects_max);
    RUN_TEST(test_grow_evens_out_smallest_first);
    RUN_TEST(test_percent);
    RUN_TEST(test_shrinks_largest_first_and_wraps_text);
    RUN_TEST(test_shrinks_no_further_than_mins);
    RUN_TEST(test_clip_scrolls_and_doesnt_shrink);
    RUN_TEST(test_clip_fits);
    RUN_TEST(test_floating);
    RUN_TEST(test_list_helpers);
    RUN_TEST(test_paint_order);
    RUN_TEST(test_hit);
    RUN_TEST(test_scroll_range);
    RUN_TEST(test_aspect);
    RUN_TEST(test_floating_clipped);
    RUN_TEST(test_snap);
    RUN_TEST(test_safety);
    RUN_TEST(test_clicks);
    RUN_TEST(test_hover);
    RUN_TEST(test_wheel);
    RUN_TEST(test_mouse_drag);
    RUN_TEST(test_scrollbar);
    RUN_TEST(test_taps);
    RUN_TEST(test_finger_scroll_and_momentum);
    RUN_TEST(test_drag_held);
    RUN_TEST(test_pinch);
    RUN_TEST(test_wheel_momentum);
    RUN_TEST(test_double_click);
    RUN_TEST(test_focus_and_keys);
    RUN_TEST(test_scroll_into_view);
    RUN_TEST(test_api_options);
    RUN_TEST(test_grow_weights);
    RUN_TEST(test_no_shrink);
    RUN_TEST(test_spread_and_align_self);
    RUN_TEST(test_wrap);
    RUN_TEST(test_grid);
    RUN_TEST(test_stretch);
    RUN_TEST(test_grid_placement);
    RUN_TEST(test_grid_alignment);
    RUN_TEST(test_basis);
    RUN_TEST(test_baseline);
    RUN_TEST(test_auto_fill);
    RUN_TEST(test_wrap_column_width);
    RUN_TEST(test_row_repeats_and_definite);
    RUN_TEST(test_grid_baseline);
    RUN_TEST(test_anchor);
    RUN_TEST(test_anchor_nested);
    RUN_TEST(test_anchor_safety);
    RUN_TEST(test_transforms);
    RUN_TEST(test_transformed_events);
    RUN_TEST(test_backface_and_placing_again);
    RUN_TEST(test_transform_safety);
    return UNITY_END();
}
