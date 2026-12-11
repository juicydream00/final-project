#include <stdio.h>
#include <string.h>
#include "store.h"

int main(void)
{
    Store store;
    store_init(&store);

    char line[LINE_SIZE];
    char cmd[LINE_SIZE];

    /* 一次讀一行，看第一個字是什麼指令，再呼叫對應的函式 */
    while (fgets(line, sizeof line, stdin) != NULL) {
        strip_newline(line);
        if (sscanf(line, "%s", cmd) != 1) continue;   /* 空行就跳過 */

        if (strcmp(cmd, "IMPORT") == 0) {
            char file[LINE_SIZE];
            sscanf(line, "%*s %s", file);              /* %*s = 跳過指令名稱 */
            cmd_import(&store, file);
        } else if (strcmp(cmd, "PRICE") == 0) {
            char pid[LINE_SIZE];
            int price;
            sscanf(line, "%*s %s %d", pid, &price);
            cmd_price(&store, pid, price);
        } else if (strcmp(cmd, "PROMO") == 0) {
            char a[LINE_SIZE], b[LINE_SIZE];
            int n, p;
            sscanf(line, "%*s %s %d %s %d", a, &n, b, &p);
            cmd_promo(&store, a, n, b, p);
        } else if (strcmp(cmd, "CART") == 0) {
            char cid[LINE_SIZE];
            sscanf(line, "%*s %s", cid);
            cmd_cart(&store, cid);
        } else if (strcmp(cmd, "ADD") == 0) {
            char cid[LINE_SIZE], pid[LINE_SIZE];
            int qty;
            sscanf(line, "%*s %s %s %d", cid, pid, &qty);
            cmd_add(&store, cid, pid, qty);
        } else if (strcmp(cmd, "CHECKOUT") == 0) {
            char cid[LINE_SIZE];
            sscanf(line, "%*s %s", cid);
            cmd_checkout(&store, cid);
        } else if (strcmp(cmd, "QUERY") == 0) {
            char pid[LINE_SIZE];
            sscanf(line, "%*s %s", pid);
            cmd_query(&store, pid);
        } else if (strcmp(cmd, "SAVE") == 0) {
            char file[LINE_SIZE];
            sscanf(line, "%*s %s", file);
            cmd_save(&store, file);
        } else if (strcmp(cmd, "LOAD") == 0) {
            char file[LINE_SIZE];
            sscanf(line, "%*s %s", file);
            cmd_load(&store, file);
        } else if (strcmp(cmd, "REPORT") == 0) {
            cmd_report(&store);
        } else if (strcmp(cmd, "QUIT") == 0) {
            break;
        }
    }

    store_free(&store);
    printf("BYE\n");
    return 0;
}
