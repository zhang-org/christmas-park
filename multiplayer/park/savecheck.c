// The saves as the game itself opens and writes them (decisions 0153, 0156): core.c's who.txt, settings and scores, from the
// version 1 files in fixtures/saves/v1 (as v2.6.0 and older wrote them). check.sh saves runs it (after test.c's saves_test).
// Includes core.c, like screens.c.
#include "core.c"
#include <assert.h>
static bool fake_env(unsigned cmd, void *data) { (void)cmd; (void)data; return true; }
static int text_of(const char *path, char *out, int size) { FILE *f = fopen(path, "rb"); if (!f) { out[0] = 0; return 0; } int n = (int)fread(out, 1, size - 1, f); out[n] = 0; fclose(f); return 1; }
static void put(const char *path, const char *text) { FILE *f = fopen(path, "w"); fputs(text, f); fclose(f); }
static void copy(const char *from, const char *to) { static char t[20000]; assert(text_of(from, t, sizeof t)); put(to, t); }
static int same(const char *a, const char *b) { static char x[20000], y[20000]; return text_of(a, x, sizeof x) && text_of(b, y, sizeof y) && !strcmp(x, y); }
static int there(const char *path) { FILE *f = fopen(path, "r"); if (f) fclose(f); return f != NULL; }
static void open_game(void) { me_chr = 0; my_id = 0; known = 0; set.music = set.sound = 1; set.music_volume = set.sound_volume = LOUDEST; retro_load_game(NULL); }
int main(int argc, char **argv) {
    const char *fx = argc > 1 ? argv[1] : "fixtures/saves/v1", *d = argc > 2 ? argv[2] : "build/saves/core";
    char a[400], b[400], t[2000];
    mkdir(d, 0777);
    snprintf(a, sizeof a, "%s/run", d); setenv("PARK_RUN", a, 1);
    static char save[400]; snprintf(save, sizeof save, "%s/who.txt", d); setenv("PARK_SAVE", save, 1);
    unsetenv("PARK_WHO"); unsetenv("PARK_START");
    env = fake_env;
    const char *names[] = { "who.txt", "who.txt.scores", "who.txt.settings" };
    for (int k = 0; k < 3; k++) { snprintf(a, sizeof a, "%s/%s", fx, names[k]); snprintf(b, sizeof b, "%s/%s", d, names[k]); copy(a, b); }
    open_game();
    assert(known && me_chr == 3 && my_id == 2864434397u); // who you are and this Miyoo's id
    assert(!set.music && set.sound && set.music_volume == 3 && set.sound_volume == 5); // the sound settings
    snprintf(a, sizeof a, "%s/who.txt", fx); assert(same(a, save)); // version 1: nothing to upgrade, not a byte changed
    snprintf(a, sizeof a, "%s/who.txt.settings", fx); snprintf(b, sizeof b, "%s.settings", save); assert(same(a, b));
    snprintf(b, sizeof b, "%s.v1.bak", save); assert(!there(b));
    snprintf(a, sizeof a, "%s/who.txt.scores", fx); snprintf(b, sizeof b, "%s.scores.v1.bak", save); assert(same(a, b)); // the scores were upgraded, the old file kept
    snprintf(b, sizeof b, "%s.scores", save); assert(save_version(b) == SCORES_VERSION);
    printf("  ok: the game opens version 1 saves: the same person, id and sound; the scores upgraded with a backup\n");
    // written by this game: who.txt with its version last (an older game still reads the first two numbers), settings with it first
    me_chr = 4; save_who(); set.music_volume = 2; settings_save();
    text_of(save, t, sizeof t); assert(!strcmp(t, "4\n2864434397\nversion 1\n"));
    snprintf(b, sizeof b, "%s.settings", save); text_of(b, t, sizeof t); assert(!strcmp(t, "version 1\nmusic 0\nsound 1\nmusic_volume 2\nsound_volume 5\n"));
    open_game(); assert(me_chr == 4 && my_id == 2864434397u && set.music_volume == 2 && !set.music);
    snprintf(b, sizeof b, "%s/who.txt.new", d); assert(!there(b));
    printf("  ok: who.txt and settings written with their version, whole (renamed), and read back the same\n");
    // a newer game's files: read, never written, and the game still opens
    put(save, "5\n77\nversion 9\n"); snprintf(b, sizeof b, "%s.settings", save); put(b, "version 9\nmusic 1\nmusic_volume 4\nbrand_new 3\n");
    open_game(); assert(me_chr == 5 && my_id == 77 && set.music && set.music_volume == 4 && who_frozen && set_frozen);
    me_chr = 6; save_who(); set.music = 0; settings_save();
    text_of(save, t, sizeof t); assert(!strcmp(t, "5\n77\nversion 9\n"));
    text_of(b, t, sizeof t); assert(!strcmp(t, "version 9\nmusic 1\nmusic_volume 4\nbrand_new 3\n"));
    printf("  ok: a newer game's who.txt and settings are read, never written\n");
    return 0;
}
