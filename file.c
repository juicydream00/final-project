#include <stdio.h>
#include <string.h>
#include "store.h"

/* SAVE：照 Appendix A 的格式，把所有資料（購物車除外）寫進檔案 */
void cmd_save(const Store *s, const char *filename)
{
    FILE *fp = fopen(filename, "w");   /* "w"：沒有就建立，有就覆蓋 */
    if (fp == NULL) {
        printf("ERR FILE_OPEN\n");
        return;
    }

    /* 1. 下一個批次編號 */
    fprintf(fp, "NEXT_BATCH %d\n", s->next_batch);

    /* 2. 商品：先數有幾個，再每個商品寫兩行（ID 和價格／名稱） */
    int product_count = 0;
    for (const Product *p = s->products; p != NULL; p = p->next) product_count++;
    fprintf(fp, "PRODUCTS %d\n", product_count);
    for (const Product *p = s->products; p != NULL; p = p->next) {
        fprintf(fp, "%s %d\n", p->id, p->price);   /* 沒價格就是 -1 */
        fprintf(fp, "%s\n", p->name);              /* 名稱自己一行，空白原封不動 */
    }

    /* 3. 促銷：0 或 1 個 */
    if (s->has_promo) {
        fprintf(fp, "PROMO 1\n");
        fprintf(fp, "%s %d %s %d\n", s->promo_a, s->promo_n, s->promo_b, s->promo_p);
    } else {
        fprintf(fp, "PROMO 0\n");
    }

    /* 4. 累計總額 */
    fprintf(fp, "TOTALS %d %d %d\n", s->revenue, s->cogs, s->gift_cost);

    /* 5. 批次：先數總共幾批，再依商品順序、FIFO 順序一批一行 */
    int batch_count = 0;
    for (const Product *p = s->products; p != NULL; p = p->next) {
        for (const Batch *b = p->head; b != NULL; b = b->next) batch_count++;
    }
    fprintf(fp, "BATCHES %d\n", batch_count);
    for (const Product *p = s->products; p != NULL; p = p->next) {
        for (const Batch *b = p->head; b != NULL; b = b->next) {
            fprintf(fp, "%s %d %d %d\n", p->id, b->id, b->qty, b->cost);
        }
    }

    fclose(fp);
    printf("OK SAVE\n");
}

/* 從檔案讀一行到 line，並拿掉行尾的換行；讀不到就給空字串 */
static void read_line(FILE *fp, char *line)
{
    if (fgets(line, LINE_SIZE, fp) == NULL) {
        line[0] = '\0';
        return;
    }
    strip_newline(line);
}

/* LOAD：用檔案裡的資料取代目前所有資料 */
void cmd_load(Store *s, const char *filename)
{
    FILE *fp = fopen(filename, "r");
    if (fp == NULL) {
        printf("ERR FILE_OPEN\n");
        return;               /* 打不開：舊資料一個都不能動，所以先檢查再清 */
    }

    /* 確定打得開，才把舊資料全部清掉（包含關閉所有購物車），回到初始狀態 */
    store_free(s);
    store_init(s);

    char line[LINE_SIZE];
    char pid[LINE_SIZE];
    int count;

    /* 1. NEXT_BATCH：照存的值放回去，不要自己算 */
    read_line(fp, line);
    sscanf(line, "NEXT_BATCH %d", &s->next_batch);

    /* 2. PRODUCTS：標題說幾個就讀幾個，每個兩行 */
    read_line(fp, line);
    sscanf(line, "PRODUCTS %d", &count);
    for (int i = 0; i < count; i++) {
        int price;
        read_line(fp, line);
        sscanf(line, "%s %d", pid, &price);

        char name[LINE_SIZE];
        read_line(fp, name);              /* 名稱整行讀，不能用 %s（會被空白切斷） */

        Product *p = get_or_create_product(s, pid, name);
        p->price = price;
    }

    /* 3. PROMO */
    read_line(fp, line);
    sscanf(line, "PROMO %d", &count);
    if (count == 1) {
        read_line(fp, line);
        sscanf(line, "%s %d %s %d", s->promo_a, &s->promo_n, s->promo_b, &s->promo_p);
        s->has_promo = 1;
    }

    /* 4. TOTALS */
    read_line(fp, line);
    sscanf(line, "TOTALS %d %d %d", &s->revenue, &s->cogs, &s->gift_cost);

    /* 5. BATCHES：檔案裡已經是 FIFO 順序，一批一批接在尾巴就會保持原順序 */
    read_line(fp, line);
    sscanf(line, "BATCHES %d", &count);
    for (int i = 0; i < count; i++) {
        int batch_id, qty, cost;
        read_line(fp, line);
        sscanf(line, "%s %d %d %d", pid, &batch_id, &qty, &cost);
        Product *p = find_product(s, pid);
        if (p != NULL) add_batch(p, batch_id, qty, cost);
    }

    fclose(fp);
    printf("OK LOAD\n");
}
