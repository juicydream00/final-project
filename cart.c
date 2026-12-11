#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "store.h"

/* 找 ID 剛好等於 cid 的購物車；找不到（或已經關閉）就回傳 NULL */
static Cart *find_cart(const Store *s, const char *cid)
{
    for (Cart *c = s->carts; c != NULL; c = c->next) {
        if (strcmp(c->id, cid) == 0) return c;
    }
    return NULL;
}

/* free 一台購物車：先 free 裡面每一項，再 free 購物車本身 */
static void free_cart(Cart *c)
{
    CartItem *it = c->items;
    while (it != NULL) {
        CartItem *next = it->next;
        free(it);
        it = next;
    }
    free(c);
}

/* 關閉購物車：從串列中拿掉並 free。之後同一個 ID 可以再開新車 */
static void close_cart(Store *s, Cart *target)
{
    Cart *prev = NULL;
    Cart *cur = s->carts;
    while (cur != NULL && cur != target) {
        prev = cur;
        cur = cur->next;
    }
    if (cur == NULL) return;

    if (prev == NULL) s->carts = cur->next;   /* 要拿掉的是第一台 */
    else prev->next = cur->next;
    free_cart(cur);
}

/* 關閉所有購物車（QUIT 和之後的 LOAD 會用到） */
void carts_free(Store *s)
{
    Cart *c = s->carts;
    while (c != NULL) {
        Cart *next = c->next;
        free_cart(c);
        c = next;
    }
    s->carts = NULL;
}

/* 在購物車裡找某個商品買了幾個；沒買就是 0 */
static int cart_qty(const Cart *c, const char *pid)
{
    for (CartItem *it = c->items; it != NULL; it = it->next) {
        if (strcmp(it->pid, pid) == 0) return it->qty;
    }
    return 0;
}

void cmd_cart(Store *s, const char *cid)
{
    Cart *c = malloc(sizeof *c);
    if (c == NULL) exit(1);
    strcpy(c->id, cid);
    c->items = NULL;

    c->next = s->carts;       /* 插在最前面就好，購物車不用排序 */
    s->carts = c;
    printf("OK CART %s\n", cid);
}

void cmd_add(Store *s, const char *cid, const char *pid, int qty)
{
    /* 題目規定：先檢查購物車，再檢查商品 */
    Cart *c = find_cart(s, cid);
    if (c == NULL) {
        printf("ERR NO_CART\n");
        return;
    }
    if (find_product(s, pid) == NULL) {
        printf("ERR NO_PRODUCT\n");
        return;
    }

    /* 跟商品串列一樣：找到正確的排序位置 */
    CartItem *prev = NULL;
    CartItem *cur = c->items;
    while (cur != NULL && strcmp(cur->pid, pid) < 0) {
        prev = cur;
        cur = cur->next;
    }

    if (cur != NULL && strcmp(cur->pid, pid) == 0) {
        cur->qty += qty;                      /* 車裡已經有：數量加上去 */
        printf("OK ADD %s %s %d\n", cid, pid, cur->qty);
        return;
    }

    CartItem *it = malloc(sizeof *it);        /* 車裡還沒有：新增一項 */
    if (it == NULL) exit(1);
    strcpy(it->pid, pid);
    it->qty = qty;
    it->next = cur;
    if (prev == NULL) c->items = it;
    else prev->next = it;
    printf("OK ADD %s %s %d\n", cid, pid, qty);
}

/* 挑一個贈品：在「有價格、有庫存」的商品中，
 * 挑「售價 − 最舊批次成本」最小的；一樣小就挑 ID 最小的。
 * 都沒有就回傳 NULL。 */
static Product *choose_gift(const Store *s)
{
    Product *best = NULL;
    int best_score = 0;
    for (Product *p = s->products; p != NULL; p = p->next) {
        if (p->price < 0 || p->head == NULL) continue;   /* 沒價格或沒庫存 */
        int score = p->price - p->head->cost;
        /* 用「<」而不是「<=」：分數一樣時保留先遇到的，也就是 ID 比較小的 */
        if (best == NULL || score < best_score) {
            best = p;
            best_score = score;
        }
    }
    return best;
}

void cmd_checkout(Store *s, const char *cid)
{
    Cart *c = find_cart(s, cid);
    if (c == NULL) {
        printf("ERR NO_CART\n");
        return;
    }

    /* ===== 1. 檢查：全部檢查完才開始動庫存 ===== */
    for (CartItem *it = c->items; it != NULL; it = it->next) {
        Product *p = find_product(s, it->pid);
        if (p->price < 0) {
            printf("ERR NO_PRICE\n");
            close_cart(s, c);                 /* 失敗也要關閉購物車 */
            return;
        }
        if (product_stock(p) < it->qty) {
            printf("ERR INSUFFICIENT %s\n", it->pid);
            close_cart(s, c);
            return;
        }
    }

    /* ===== 2. 算錢 ===== */
    /* 促銷成立嗎？要有促銷，而且車裡的 A 至少 N 個 */
    int promo_on = s->has_promo && cart_qty(c, s->promo_a) >= s->promo_n;

    printf("RECEIPT %s\n", cid);
    int total = 0;
    for (CartItem *it = c->items; it != NULL; it = it->next) {
        Product *p = find_product(s, it->pid);
        int percent = 100;
        if (promo_on && strcmp(it->pid, s->promo_b) == 0) {
            percent = s->promo_p;             /* 這行是 B：打折 */
        }
        int subtotal = (p->price * it->qty * percent + 50) / 100;
        total += subtotal;

        if (percent == 100) {
            printf("  %s x%d @%d = %d\n", it->pid, it->qty, p->price, subtotal);
        } else {
            printf("  %s x%d @%d *%d%% = %d\n", it->pid, it->qty, p->price, percent, subtotal);
        }
    }

    /* ===== 3. FIFO 扣庫存，算成本 ===== */
    int cost = 0;
    for (CartItem *it = c->items; it != NULL; it = it->next) {
        Product *p = find_product(s, it->pid);
        cost += take_fifo(p, it->qty);
    }
    printf("TOTAL %d\n", total);
    printf("COST %d\n", cost);

    /* ===== 4. 贈品：每滿 1000 元送 1 個，每個都重新挑 ===== */
    int gifts_owed = total / 1000;
    int gifts_given = 0;
    int gift_cost = 0;
    while (gifts_given < gifts_owed) {
        Product *g = choose_gift(s);
        if (g == NULL) break;                 /* 沒東西可送了 */
        int unit_cost = g->head->cost;        /* 先記下成本，take_fifo 可能會把這批 free 掉 */
        take_fifo(g, 1);
        printf("GIFT %s @%d\n", g->id, unit_cost);
        gift_cost += unit_cost;
        gifts_given++;
    }
    if (gifts_given == 0) printf("GIFT none\n");
    if (gifts_given < gifts_owed) printf("GIFT_SHORT %d\n", gifts_owed - gifts_given);

    /* ===== 5. 結算，加到累計總額 ===== */
    printf("PROFIT %d\n", total - cost - gift_cost);
    s->revenue += total;
    s->cogs += cost;
    s->gift_cost += gift_cost;

    close_cart(s, c);
}
