/*
 * Smart Campus Lost and Found Assistance System
 * Console program in C: report, search, smart-match, resolve, summary.
 * Data is saved in a binary file (lostfound.dat) between runs.
 *
 * Compile: gcc lost_found.c -o lost_found
 * Run:     ./lost_found
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define MAX_ITEMS 500
#define DATA_FILE "lostfound.dat"
#define LOST  0
#define FOUND 1

typedef struct {
    int  id, type, done;            /* type: LOST or FOUND, done: 1 = resolved */
    char name[40], category[20], location[30];
    char date[11], desc[100], contact[40];
} Item;

static Item items[MAX_ITEMS];
static int  count = 0, nextId = 1;

static const char *CATS[] = {"Electronics", "ID / Cards", "Books", "Bags",
                             "Keys", "Clothing", "Bottle / Lunch", "Other"};
static const char *LOCS[] = {"Library", "Canteen", "Main Block", "Hostel",
                             "Sports Ground", "Parking", "Labs"};
#define NCATS (int)(sizeof CATS / sizeof CATS[0])
#define NLOCS (int)(sizeof LOCS / sizeof LOCS[0])

/* ---------- file handling ---------- */
static void saveData(void) {
    FILE *f = fopen(DATA_FILE, "wb");
    if (!f) { printf("Warning: could not save data.\n"); return; }
    fwrite(&count, sizeof count, 1, f);
    fwrite(items, sizeof(Item), count, f);
    fclose(f);
}

static void loadData(void) {
    FILE *f = fopen(DATA_FILE, "rb");
    if (!f) return;
    if (fread(&count, sizeof count, 1, f) != 1 || count < 0 || count > MAX_ITEMS ||
        fread(items, sizeof(Item), count, f) != (size_t)count)
        count = 0;
    fclose(f);
    for (int i = 0; i < count; i++)
        if (items[i].id >= nextId) nextId = items[i].id + 1;
}

/* ---------- input helpers ---------- */
static void readLine(const char *prompt, char *buf, int size) {
    printf("%s", prompt);
    if (!fgets(buf, size, stdin)) { buf[0] = '\0'; return; }
    if (!strchr(buf, '\n')) { int c; while ((c = getchar()) != '\n' && c != EOF); }
    buf[strcspn(buf, "\n")] = '\0';
}

static int readInt(const char *prompt) {
    char b[16];
    readLine(prompt, b, sizeof b);
    return atoi(b);
}

static void pick(const char *title, const char **opts, int n, char *out, int size) {
    printf("%s\n", title);
    for (int i = 0; i < n; i++) printf("  %d. %s\n", i + 1, opts[i]);
    int c = readInt("Choice: ");
    if (c < 1 || c > n) c = 1;
    snprintf(out, size, "%s", opts[c - 1]);
}

/* ---------- string and date helpers ---------- */
static void lower(const char *s, char *out, int size) {
    int i = 0;
    for (; s[i] && i < size - 1; i++) out[i] = (char)tolower((unsigned char)s[i]);
    out[i] = '\0';
}

static int containsCI(const char *hay, const char *needle) {
    char h[300], n[100];
    lower(hay, h, sizeof h);
    lower(needle, n, sizeof n);
    return strstr(h, n) != NULL;
}

static int equalCI(const char *a, const char *b) {
    char x[100], y[100];
    lower(a, x, sizeof x);
    lower(b, y, sizeof y);
    return strcmp(x, y) == 0;
}

static int validDate(const char *s, int *days) {
    int y, m, d;
    if (sscanf(s, "%d-%d-%d", &y, &m, &d) != 3) return 0;
    if (y < 2000 || y > 2100 || m < 1 || m > 12 || d < 1 || d > 31) return 0;
    if (days) *days = y * 372 + m * 31 + d;   /* approximate day number */
    return 1;
}

/* ---------- smart matching (0 to 100) ---------- */
static int score(const Item *a, const Item *b) {
    if (a->type == b->type || a->done || b->done) return 0;
    int s = 0, da = 0, db = 0;

    if (equalCI(a->category, b->category)) s += 30;
    if (equalCI(a->location, b->location)) s += 25;

    if (validDate(a->date, &da) && validDate(b->date, &db)) {
        int diff = abs(da - db);
        s += diff <= 2 ? 15 : (diff <= 7 ? 8 : 0);
    }

    char tmp[160], hay[160];
    snprintf(tmp, sizeof tmp, "%s %s", a->name, a->desc);
    snprintf(hay, sizeof hay, "%s %s", b->name, b->desc);
    int words = 0;
    for (char *t = strtok(tmp, " ,.;:-/"); t; t = strtok(NULL, " ,.;:-/"))
        if (strlen(t) > 2 && containsCI(hay, t)) words++;
    s += words * 15 > 30 ? 30 : words * 15;

    return s > 100 ? 100 : s;
}

static int findBest(const Item *it, int *bestScore) {
    int best = -1;
    *bestScore = 0;
    for (int i = 0; i < count; i++) {
        int s = score(it, &items[i]);
        if (s >= 50 && s > *bestScore) { *bestScore = s; best = i; }
    }
    return best;
}

/* ---------- display ---------- */
static void printItem(const Item *it, int showMatch) {
    printf("\n[#%d] %-8s %s\n", it->id,
           it->done ? "RESOLVED" : (it->type == LOST ? "LOST" : "FOUND"), it->name);
    printf("     %s | %s | %s\n     %s\n     Contact: %s\n",
           it->category, it->location, it->date, it->desc, it->contact);
    if (showMatch && !it->done) {
        int s, b = findBest(it, &s);
        if (b >= 0)
            printf("     >> Possible match: #%d %s (%s) %d%%, contact %s\n",
                   items[b].id, items[b].name, items[b].location, s, items[b].contact);
    }
}

static int indexOfId(int id) {
    for (int i = 0; i < count; i++) if (items[i].id == id) return i;
    return -1;
}

/* ---------- features ---------- */
static void addItem(int type) {
    if (count >= MAX_ITEMS) { printf("Database full.\n"); return; }
    Item it;
    memset(&it, 0, sizeof it);
    it.id = nextId;
    it.type = type;

    readLine("Item name: ", it.name, sizeof it.name);
    pick("Category:", CATS, NCATS, it.category, sizeof it.category);
    pick("Location:", LOCS, NLOCS, it.location, sizeof it.location);
    do readLine("Date (YYYY-MM-DD): ", it.date, sizeof it.date);
    while (!validDate(it.date, NULL) && printf("Invalid date. Try again.\n"));
    readLine("Description (colour, brand, marks): ", it.desc, sizeof it.desc);
    readLine("Your contact (email or phone): ", it.contact, sizeof it.contact);

    if (!it.name[0] || !it.contact[0]) { printf("Name and contact are required. Not saved.\n"); return; }

    items[count++] = it;
    nextId++;
    saveData();
    printf("Saved as #%d.\n", it.id);

    int s, b = findBest(&items[count - 1], &s);
    if (b >= 0)
        printf("Possible match: #%d %s at %s (%d%%). Contact: %s\n",
               items[b].id, items[b].name, items[b].location, s, items[b].contact);
    else
        printf("No match yet. It will be flagged when a matching report arrives.\n");
}

/* filter: 0 open items, 1 open lost, 2 open found, 3 resolved */
static void listItems(int filter) {
    int shown = 0;
    for (int i = 0; i < count; i++) {
        Item *it = &items[i];
        int ok = filter == 3 ? it->done
               : !it->done && (filter == 0 || (filter == 1 && it->type == LOST) ||
                               (filter == 2 && it->type == FOUND));
        if (ok) { printItem(it, 1); shown++; }
    }
    if (!shown) printf("No items to show.\n");
}

static void searchItems(void) {
    char kw[40];
    readLine("Search keyword: ", kw, sizeof kw);
    int shown = 0;
    for (int i = 0; i < count; i++) {
        char all[300];
        snprintf(all, sizeof all, "%s %s %s %s", items[i].name, items[i].desc,
                 items[i].location, items[i].category);
        if (kw[0] && containsCI(all, kw)) { printItem(&items[i], 1); shown++; }
    }
    if (!shown) printf("Nothing found for \"%s\".\n", kw);
}

static void showMatches(void) {
    int found = 0;
    for (int i = 0; i < count; i++) {
        if (items[i].type != LOST || items[i].done) continue;
        int s, b = findBest(&items[i], &s);
        if (b >= 0) {
            printf("\nLOST  #%d %s (%s)\n  <-> FOUND #%d %s (%s)  %d%% match\n  Owner: %s | Finder: %s\n",
                   items[i].id, items[i].name, items[i].location,
                   items[b].id, items[b].name, items[b].location, s,
                   items[i].contact, items[b].contact);
            found++;
        }
    }
    if (!found) printf("No matches at the moment.\n");
}

static void resolveItem(void) {
    int i = indexOfId(readInt("Item ID to mark recovered/returned: "));
    if (i < 0) { printf("ID not found.\n"); return; }
    items[i].done = 1;
    saveData();
    printf("Item #%d marked as resolved.\n", items[i].id);
}

static void deleteItem(void) {
    int i = indexOfId(readInt("Item ID to delete: "));
    if (i < 0) { printf("ID not found.\n"); return; }
    for (int j = i; j < count - 1; j++) items[j] = items[j + 1];
    count--;
    saveData();
    printf("Deleted.\n");
}

static void summary(void) {
    int lost = 0, found = 0, done = 0, perLoc[NLOCS] = {0};
    for (int i = 0; i < count; i++) {
        if (items[i].done) done++;
        else if (items[i].type == LOST) lost++;
        else found++;
        for (int k = 0; k < NLOCS; k++)
            if (equalCI(items[i].location, LOCS[k])) perLoc[k]++;
    }
    int top = 0;
    for (int k = 1; k < NLOCS; k++) if (perLoc[k] > perLoc[top]) top = k;

    printf("\n===== SUMMARY =====\n");
    printf("Total reports : %d\nOpen lost     : %d\nOpen found    : %d\nResolved      : %d\n",
           count, lost, found, done);
    printf("Recovery rate : %d%%\n", count ? done * 100 / count : 0);
    if (count) printf("Top hotspot   : %s (%d reports)\n", LOCS[top], perLoc[top]);
    printf("\nReports by location:\n");
    for (int k = 0; k < NLOCS; k++) {
        printf("  %-14s %2d ", LOCS[k], perLoc[k]);
        for (int j = 0; j < perLoc[k]; j++) putchar('#');
        putchar('\n');
    }
}

/* ---------- main menu ---------- */
int main(void) {
    loadData();
    for (;;) {
        printf("\n=== SMART CAMPUS LOST AND FOUND ===\n"
               " 1. Report lost item\n 2. Report found item\n 3. View open items\n"
               " 4. View lost items\n 5. View found items\n 6. View resolved items\n"
               " 7. Search\n 8. Show smart matches\n 9. Mark item resolved\n"
               "10. Delete item\n11. Summary\n 0. Exit\n");
        switch (readInt("Choose: ")) {
            case 1:  addItem(LOST);  break;
            case 2:  addItem(FOUND); break;
            case 3:  listItems(0);   break;
            case 4:  listItems(1);   break;
            case 5:  listItems(2);   break;
            case 6:  listItems(3);   break;
            case 7:  searchItems();  break;
            case 8:  showMatches();  break;
            case 9:  resolveItem();  break;
            case 10: deleteItem();   break;
            case 11: summary();      break;
            case 0:  saveData(); printf("Goodbye.\n"); return 0;
            default: printf("Invalid choice.\n");
        }
    }
}
