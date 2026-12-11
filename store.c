#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "store.h"

/* 開始時：沒有商品、沒有促銷、所有總額都是 0、批次從 1 開始 */
void store_init(Store *s)
{
    s->products = NULL;
    s->carts = NULL;
    s->has_promo = 0;
    s->promo_a[0] = '\0';
    s->promo_n = 0;
    s->promo_b[0] = '\0';
    s->promo_p = 0;
    s->next_batch = 1;
    s->revenue = 0;
    s->cogs = 0;
    s->gift_cost = 0;
}

/* 先 free 所有購物車；再 free 每個商品裡的所有批次，最後 free 商品本身 */
void store_free(Store *s)
{
    carts_free(s);

    Product *p = s->products;
    while (p != NULL) {
        Product *next_product = p->next;   /* free 之前先記住下一個 */

        Batch *b = p->head;
        while (b != NULL) {
            Batch *next_batch = b->next;
            free(b);
            b = next_batch;
        }

        free(p);
        p = next_product;
    }
    s->products = NULL;
}

/* 把行尾的 '\n' 和 '\r'（Windows 換行）拿掉；空白不能動，因為名稱可能以空白結尾 */
void strip_newline(char *line)
{
    size_t n = strlen(line);
    while (n > 0 && (line[n - 1] == '\n' || line[n - 1] == '\r')) {
        line[n - 1] = '\0';
        n--;
    }
}

/* 找 ID 剛好等於 pid 的商品；找不到就回傳 NULL */
Product *find_product(const Store *s, const char *pid)
{
    Product *p = s->products;
    while (p != NULL) {
        int c = strcmp(p->id, pid);
        if (c == 0) return p;
        if (c > 0) return NULL;   /* 串列有排序：已經走過頭，後面不可能有 */
        p = p->next;
    }
    return NULL;
}

/* 有這個商品就直接回傳；沒有就建立一個新的，插在正確的排序位置 */
Product *get_or_create_product(Store *s, const char *pid, const char *name)
{
    Product *prev = NULL;
    Product *cur = s->products;

    /* 往後走，直到 cur 的 ID >= pid */
    while (cur != NULL && strcmp(cur->id, pid) < 0) {
        prev = cur;
        cur = cur->next;
    }
    if (cur != NULL && strcmp(cur->id, pid) == 0) {
        return cur;               /* 已經存在 */
    }

    Product *p = malloc(sizeof *p);
    if (p == NULL) exit(1);
    strcpy(p->id, pid);
    strcpy(p->name, name);
    p->price = -1;                /* 新商品還沒有價格 */
    p->head = NULL;
    p->tail = NULL;

    /* 插在 prev 和 cur 中間 */
    p->next = cur;
    if (prev == NULL) s->products = p;    /* 插在最前面 */
    else prev->next = p;
    return p;
}

/* 把一個新批次接在商品批次串列的最後面 */
void add_batch(Product *p, int batch_id, int qty, int cost)
{
    Batch *b = malloc(sizeof *b);
    if (b == NULL) exit(1);
    b->id = batch_id;
    b->qty = qty;
    b->cost = cost;
    b->next = NULL;

    if (p->tail == NULL) p->head = b;     /* 原本沒有批次 */
    else p->tail->next = b;
    p->tail = b;
}

/* 把所有批次的剩餘數量加起來 */
int product_stock(const Product *p)
{
    int total = 0;
    for (const Batch *b = p->head; b != NULL; b = b->next) {
        total += b->qty;
    }
    return total;
}

/* FIFO 拿貨：從最舊的批次（head）開始拿 qty 個，回傳這些貨的總成本。
 * 一個批次被拿光，就立刻把它從串列移除並 free。
 * 呼叫前要先確定庫存夠。 */
int take_fifo(Product *p, int qty)
{
    int cost = 0;
    while (qty > 0 && p->head != NULL) {
        Batch *b = p->head;
        int take = (b->qty < qty) ? b->qty : qty;  /* 這批能拿多少就拿多少 */

        cost += take * b->cost;
        b->qty -= take;
        qty -= take;

        if (b->qty == 0) {                /* 這批用完了 → 移除 */
            p->head = b->next;
            if (p->head == NULL) p->tail = NULL;   /* 它是最後一批：tail 也要清掉 */
            free(b);
        }
    }
    return cost;
}

/* IMPORT：一行的格式是 pid###name@@@qty&&&cost */
void cmd_import(Store *s, const char *filename)
{
    FILE *fp = fopen(filename, "r");
    if (fp == NULL) {
        printf("ERR FILE_OPEN\n");
        return;                   /* 什麼都沒改 */
    }

    char line[LINE_SIZE];
    int count = 0;
    while (fgets(line, sizeof line, fp) != NULL) {
        strip_newline(line);

        char *mark1 = strstr(line, "###");
        if (mark1 == NULL) continue;
        char *mark2 = strstr(mark1 + 3, "@@@");
        if (mark2 == NULL) continue;
        char *mark3 = strstr(mark2 + 3, "&&&");
        if (mark3 == NULL) continue;

        /* 在三個記號的位置放 '\0'，一行就切成四個字串 */
        *mark1 = '\0';
        *mark2 = '\0';
        *mark3 = '\0';
        char *pid  = line;
        char *name = mark1 + 3;
        int qty    = atoi(mark2 + 3);
        int cost   = atoi(mark3 + 3);

        Product *p = get_or_create_product(s, pid, name);
        add_batch(p, s->next_batch, qty, cost);
        s->next_batch++;
        count++;
    }
    fclose(fp);
    printf("OK IMPORT %d\n", count);
}

void cmd_price(Store *s, const char *pid, int price)
{
    Product *p = find_product(s, pid);
    if (p == NULL) {
        printf("ERR NO_PRODUCT\n");
        return;
    }
    p->price = price;
    printf("OK PRICE %s %d\n", pid, price);
}

void cmd_promo(Store *s, const char *a, int n, const char *b, int p)
{
    s->has_promo = 1;
    strcpy(s->promo_a, a);
    s->promo_n = n;
    strcpy(s->promo_b, b);
    s->promo_p = p;
    printf("OK PROMO\n");
}

void cmd_query(const Store *s, const char *pid)
{
    Product *p = find_product(s, pid);
    if (p == NULL) {
        printf("ERR NO_PRODUCT\n");
        return;
    }

    printf("QUERY %s %s price=", p->id, p->name);
    if (p->price < 0) printf("none");
    else printf("%d", p->price);
    printf(" stock=%d\n", product_stock(p));

    for (const Batch *b = p->head; b != NULL; b = b->next) {
        printf("  #%d qty=%d cost=%d\n", b->id, b->qty, b->cost);
    }
}

void cmd_report(const Store *s)
{
    printf("REPORT\n");
    for (const Product *p = s->products; p != NULL; p = p->next) {
        int stock = product_stock(p);
        if (stock == 0) continue;          /* 只列有庫存的商品 */

        int value = 0;
        for (const Batch *b = p->head; b != NULL; b = b->next) {
            value += b->qty * b->cost;
        }
        printf("  %s stock=%d value=%d\n", p->id, stock, value);
    }
    printf("REVENUE %d\n", s->revenue);
    printf("COGS %d\n", s->cogs);
    printf("GIFTCOST %d\n", s->gift_cost);
    printf("PROFIT %d\n", s->revenue - s->cogs - s->gift_cost);
}
