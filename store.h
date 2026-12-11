#ifndef STORE_H
#define STORE_H

#define ID_SIZE   16   /* 15  + '\0' */
#define NAME_SIZE 32   /* 31  + '\0' */
#define LINE_SIZE 200  /*  128  */

/* 一批一行 */
typedef struct Batch {
    int id;              /* 批次號碼 */
    int qty;             /* 這批剩幾個 */
    int cost;            /* 每個的成本 */
    struct Batch *next;  /* 下一批 */
} Batch;

/* 一個商品 */
typedef struct Product {
    char id[ID_SIZE];
    char name[NAME_SIZE];
    int price;            
    Batch *head;            /* 最舊的批次（賣的時候先從這裡拿：FIFO） */
    Batch *tail;            /* 最新的批次（進貨時接在這後面） */
    struct Product *next;   /* 下一個商品；整條串列依 ID 由小到大排好 */
} Product;

/* 購物車裡的一項商品 */
typedef struct CartItem {
    char pid[ID_SIZE];      /* 哪個商品 */
    int qty;                /* 買幾個 */
    struct CartItem *next;  /* 下一項；依商品 ID 由小到大排好 */
} CartItem;

/* 一台購物車 */
typedef struct Cart {
    char id[ID_SIZE];
    CartItem *items;        /* 車裡的商品串列 */
    struct Cart *next;      /* 下一台購物車 */
} Cart;

/* 整間店的所有資料 */
typedef struct Store {
    Product *products;      /* 商品串列的第一個 */
    Cart *carts;            /* 開著的購物車串列 */

    int has_promo;          /* 0 = 沒有促銷，1 = 有 */
    char promo_a[ID_SIZE];  /* 買 A ... */
    int promo_n;            /* ... 至少 N 個 */
    char promo_b[ID_SIZE];  /* B 就打折 */
    int promo_p;            /* 打 P% */

    int next_batch;         /* 下一個要用的批次編號，從 1 開始 */
    int revenue;            /* 累計營收 */
    int cogs;               /* 累計銷貨成本 */
    int gift_cost;          /* 累計贈品成本 */
} Store;

/* ---- store.c：商品與批次 ---- */
void store_init(Store *s);
void store_free(Store *s);
void strip_newline(char *line);

Product *find_product(const Store *s, const char *pid);
Product *get_or_create_product(Store *s, const char *pid, const char *name);
void add_batch(Product *p, int batch_id, int qty, int cost);
int product_stock(const Product *p);

void cmd_import(Store *s, const char *filename);
void cmd_price(Store *s, const char *pid, int price);
void cmd_promo(Store *s, const char *a, int n, const char *b, int p);
void cmd_query(const Store *s, const char *pid);
void cmd_report(const Store *s);
int take_fifo(Product *p, int qty);

/* ---- cart.c：購物車與結帳 ---- */
void carts_free(Store *s);
void cmd_cart(Store *s, const char *cid);
void cmd_add(Store *s, const char *cid, const char *pid, int qty);
void cmd_checkout(Store *s, const char *cid);

/* ---- file.c：存檔與讀檔 ---- */
void cmd_save(const Store *s, const char *filename);
void cmd_load(Store *s, const char *filename);

#endif
