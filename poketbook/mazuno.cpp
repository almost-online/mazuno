#include "inkview.h"

#include <stdio.h>
#include <stdlib.h>
#include <time.h>

// PocketBook 301 has a 600x800 portrait display.  The maze deliberately uses
// larger cells than the Arduino version so it remains easy to read on E Ink.
// Keep both dimensions odd because the maze generator works on odd grid lines.
static const int MAZE_WIDTH = 19;
static const int MAZE_HEIGHT = 23;
static const int MAX_SCORES = 5;
static const int STEP_LIMIT = 300;
static const int BLOCK_SIZE = 30;
static const int CELL_PADDING = 3;
static const int PLAYER_INSET = 7;
static const int EXIT_BORDER = 4;

enum CellType {
    EMPTY = 0,
    WALL = 1,
    STAR = 2,
    HEART = 3,
    EXIT = 4
};

struct Cell {
    unsigned char type;
    unsigned char dirs;
    bool visited;
};

struct ScoreEntry {
    int level;
    int score;
};

static Cell maze[MAZE_WIDTH * MAZE_HEIGHT];
static ScoreEntry scores[MAX_SCORES];
static int player_x;
static int player_y;
static int steps;
static int stars;
static int hearts;
static int level;
static int total_score;
static int exit_x;
static int exit_y;
static int board_position;
static bool game_over;
static bool showing_scores;
static ifont *title_font;
static ifont *body_font;

static int cell_index(int x, int y)
{
    return y * MAZE_WIDTH + x;
}

static Cell &cell(int x, int y)
{
    return maze[cell_index(x, y)];
}

static void draw_text(int x, int y, int width, int height, const char *text,
                      int flags = ALIGN_LEFT)
{
    DrawTextRect(x, y, width, height, text, flags);
}

static void draw_centered(int y, const char *text)
{
    draw_text(0, y, ScreenWidth(), 46, text, ALIGN_CENTER | VALIGN_MIDDLE);
}

static void render_header()
{
    char header[128];
    snprintf(header, sizeof(header), "MAZUNO    LEVEL %d    STEPS %d    STARS %d    HEARTS %d",
             level, steps > 0 ? steps : 0, stars, hearts);
    FillArea(0, 0, ScreenWidth(), 50, WHITE);
    SetFont(body_font, BLACK);
    draw_text(12, 8, ScreenWidth() - 24, 34, header, ALIGN_CENTER | VALIGN_MIDDLE);
    DrawLine(12, 48, ScreenWidth() - 12, 48, BLACK);
}

static void draw_star_sprite(int x, int y, int size)
{
    const int unit = size / 5;
    const int left = x + unit;
    const int top = y + unit;

    FillArea(x + 2 * unit, top, unit, 3 * unit, BLACK);
    FillArea(left, y + 2 * unit, 3 * unit, unit, BLACK);
    FillArea(x + unit, y + 3 * unit, 3 * unit, unit, BLACK);
    FillArea(x + 2 * unit, y + 4 * unit, unit, unit, BLACK);
}

static void draw_heart_sprite(int x, int y, int size)
{
    const int unit = size / 5;

    FillArea(x + unit, y + unit, unit, unit, BLACK);
    FillArea(x + 3 * unit, y + unit, unit, unit, BLACK);
    FillArea(x, y + 2 * unit, 5 * unit, unit, BLACK);
    FillArea(x + unit, y + 3 * unit, 3 * unit, unit, BLACK);
    FillArea(x + 2 * unit, y + 4 * unit, unit, unit, BLACK);
}

static void draw_cell(int x, int y, int left, int top, int cell_size)
{
    const Cell &current = cell(x, y);
    const int px = left + x * cell_size;
    const int py = top + y * cell_size;

    FillArea(px, py, cell_size, cell_size, WHITE);

    if (current.type == WALL) {
        FillArea(px, py, cell_size, cell_size, BLACK);
    } else if (current.type == STAR) {
        draw_star_sprite(px + CELL_PADDING, py + CELL_PADDING,
                         cell_size - 2 * CELL_PADDING);
    } else if (current.type == HEART) {
        draw_heart_sprite(px + CELL_PADDING, py + CELL_PADDING,
                          cell_size - 2 * CELL_PADDING);
    } else if (current.type == EXIT) {
        DrawRect(px + EXIT_BORDER, py + EXIT_BORDER,
                 cell_size - 2 * EXIT_BORDER, cell_size - 2 * EXIT_BORDER, BLACK);
    }
}

static void draw_player(int x, int y, int left, int top, int cell_size)
{
    const int px = left + x * cell_size;
    const int py = top + y * cell_size;

    FillArea(px + PLAYER_INSET, py + PLAYER_INSET,
             cell_size - 2 * PLAYER_INSET, cell_size - 2 * PLAYER_INSET, BLACK);
}

static void render_game()
{
    const int board_top = 58;
    const int cell_size = BLOCK_SIZE;
    const int board_width = MAZE_WIDTH * cell_size;
    const int left = (ScreenWidth() - board_width) / 2;
    const int top = board_top;
    int x;
    int y;

    ClearScreen();
    render_header();

    for (y = 0; y < MAZE_HEIGHT; ++y) {
        for (x = 0; x < MAZE_WIDTH; ++x) {
            draw_cell(x, y, left, top, cell_size);
        }
    }

    draw_player(player_x, player_y, left, top, cell_size);
    FullUpdate();
}

static void render_move(int old_x, int old_y, bool exit_changed)
{
    const int board_top = 58;
    const int cell_size = BLOCK_SIZE;
    const int board_width = MAZE_WIDTH * cell_size;
    const int left = (ScreenWidth() - board_width) / 2;
    const int top = board_top;
    int update_left;
    int update_top;
    int update_right;
    int update_bottom;

    render_header();
    PartialUpdate(0, 0, ScreenWidth(), 50);

    draw_cell(old_x, old_y, left, top, cell_size);
    draw_cell(player_x, player_y, left, top, cell_size);
    draw_player(player_x, player_y, left, top, cell_size);

    update_left = old_x < player_x ? old_x : player_x;
    update_top = old_y < player_y ? old_y : player_y;
    update_right = old_x > player_x ? old_x : player_x;
    update_bottom = old_y > player_y ? old_y : player_y;

    if (exit_changed) {
        draw_cell(exit_x, exit_y, left, top, cell_size);
        if (exit_x < update_left)
            update_left = exit_x;
        if (exit_y < update_top)
            update_top = exit_y;
        if (exit_x > update_right)
            update_right = exit_x;
        if (exit_y > update_bottom)
            update_bottom = exit_y;
    }

    PartialUpdate(left + update_left * cell_size,
                  top + update_top * cell_size,
                  (update_right - update_left + 1) * cell_size,
                  (update_bottom - update_top + 1) * cell_size);
}

static void render_message(const char *title, const char *line_one,
                           const char *line_two)
{
    ClearScreen();
    SetFont(title_font, BLACK);
    draw_centered(150, title);
    SetFont(body_font, BLACK);
    draw_centered(300, line_one);
    draw_centered(350, line_two);
    FullUpdate();
}

static void carve_maze()
{
    int stack[MAZE_WIDTH * MAZE_HEIGHT];
    int stack_size = 0;
    int x;
    int y;

    for (y = 0; y < MAZE_HEIGHT; ++y) {
        for (x = 0; x < MAZE_WIDTH; ++x) {
            cell(x, y).type = WALL;
            cell(x, y).dirs = 0;
            cell(x, y).visited = false;
        }
    }

    x = 1;
    y = 1;
    cell(x, y).type = EMPTY;
    cell(x, y).visited = true;
    stack[stack_size++] = cell_index(x, y);

    while (stack_size > 0) {
        const int directions[4][2] = {{2, 0}, {-2, 0}, {0, 2}, {0, -2}};
        int available[4];
        int count = 0;
        int direction;
        int next_x;
        int next_y;

        x = stack[stack_size - 1] % MAZE_WIDTH;
        y = stack[stack_size - 1] / MAZE_WIDTH;

        for (direction = 0; direction < 4; ++direction) {
            next_x = x + directions[direction][0];
            next_y = y + directions[direction][1];
            if (next_x > 0 && next_x < MAZE_WIDTH - 1 &&
                next_y > 0 && next_y < MAZE_HEIGHT - 1 &&
                !cell(next_x, next_y).visited) {
                available[count++] = direction;
            }
        }

        if (count == 0) {
            --stack_size;
            continue;
        }

        direction = available[rand() % count];
        next_x = x + directions[direction][0];
        next_y = y + directions[direction][1];
        cell(x + directions[direction][0] / 2,
             y + directions[direction][1] / 2).type = EMPTY;
        cell(next_x, next_y).type = EMPTY;
        cell(next_x, next_y).visited = true;
        stack[stack_size++] = cell_index(next_x, next_y);
    }
}

static void place_bonuses()
{
    int placed_stars = 0;
    int placed_hearts = 0;
    int attempts = 0;

    while ((placed_stars < level || placed_hearts < level * 2) && attempts < 5000) {
        const int x = 1 + (rand() % (MAZE_WIDTH - 2));
        const int y = 1 + (rand() % (MAZE_HEIGHT - 2));
        Cell &target = cell(x, y);
        ++attempts;

        if (target.type != EMPTY || (x == player_x && y == player_y))
            continue;

        if (placed_stars < level && (rand() % 3 != 0)) {
            target.type = STAR;
            ++placed_stars;
        } else if (placed_hearts < level * 2) {
            target.type = HEART;
            ++placed_hearts;
        }
    }

    stars = placed_stars;
    hearts = placed_hearts;
}

static void start_level(bool redraw = true)
{
    player_x = 0;
    player_y = 1;
    steps = STEP_LIMIT;
    exit_x = MAZE_WIDTH - 1;
    exit_y = 1 + 2 * (rand() % ((MAZE_HEIGHT - 1) / 2));

    carve_maze();
    cell(0, 1).type = EMPTY;
    cell(exit_x, exit_y).type = WALL;
    cell(exit_x - 1, exit_y).type = EMPTY;
    place_bonuses();
    if (redraw)
        render_game();
}

static void add_score()
{
    int gained = steps + hearts * 2;
    if (gained < 0)
        gained = 0;
    total_score += gained;
}

static void show_scoreboard()
{
    int i;
    char line[80];

    ClearScreen();
    SetFont(title_font, BLACK);
    draw_centered(50, "MAZUNO SCORE BOARD");
    SetFont(body_font, BLACK);
    for (i = 0; i < MAX_SCORES; ++i) {
        if (scores[i].score == 0) {
            snprintf(line, sizeof(line), "%d. ---", i + 1);
        } else {
            snprintf(line, sizeof(line), "%d. %d points (level %d)", i + 1,
                     scores[i].score, scores[i].level);
        }
        draw_text(100, 150 + i * 54, ScreenWidth() - 200, 42, line,
                  i == board_position ? ALIGN_CENTER | VALIGN_MIDDLE : ALIGN_LEFT | VALIGN_MIDDLE);
    }
    snprintf(line, sizeof(line), "Your score: %d points (level %d)", total_score, level);
    draw_text(0, 500, ScreenWidth(), 42, line, ALIGN_CENTER | VALIGN_MIDDLE);
    draw_text(0, 680, ScreenWidth(), 42, "OK: new game    BACK: exit", ALIGN_CENTER | VALIGN_MIDDLE);
    FullUpdate();
}

static void save_score()
{
    int position = MAX_SCORES;
    int i;

    for (i = 0; i < MAX_SCORES; ++i) {
        if (total_score > scores[i].score) {
            position = i;
            break;
        }
    }

    if (position < MAX_SCORES) {
        for (i = MAX_SCORES - 1; i > position; --i)
            scores[i] = scores[i - 1];
        scores[position].level = level;
        scores[position].score = total_score;
        board_position = position;
    } else {
        board_position = MAX_SCORES - 1;
    }
}

static void finish_game()
{
    char line[80];
    add_score();
    game_over = true;
    save_score();
    snprintf(line, sizeof(line), "Total score: %d", total_score);
    render_message("GAME OVER", line, "Press OK for the scoreboard");
}

static bool can_move(int x, int y)
{
    return x >= 0 && x < MAZE_WIDTH && y >= 0 && y < MAZE_HEIGHT &&
           cell(x, y).type != WALL;
}

static void move_player(int dx, int dy)
{
    const int old_x = player_x;
    const int old_y = player_y;
    const int next_x = player_x + dx;
    const int next_y = player_y + dy;
    bool exit_changed = false;

    if (!can_move(next_x, next_y) || steps <= 0)
        return;

    player_x = next_x;
    player_y = next_y;
    --steps;

    if (cell(player_x, player_y).type == STAR) {
        cell(player_x, player_y).type = EMPTY;
        --stars;
    } else if (cell(player_x, player_y).type == HEART) {
        cell(player_x, player_y).type = EMPTY;
        --hearts;
        steps += 4;
    }

    if (stars == 0 && cell(exit_x, exit_y).type != EXIT) {
        cell(exit_x, exit_y).type = EXIT;
        exit_changed = true;
    }

    if (player_x == exit_x && player_y == exit_y && stars == 0) {
        add_score();
        ++level;
        start_level();
    } else if (steps <= 0) {
        finish_game();
    } else {
        render_move(old_x, old_y, exit_changed);
    }
}

static void new_game(bool redraw = true)
{
    level = 1;
    total_score = 0;
    game_over = false;
    showing_scores = false;
    start_level(redraw);
}

static int main_handler(int event_type, int param_one, int param_two)
{
    (void)param_two;

    if (event_type == EVT_INIT) {
        srand((unsigned int)time(NULL));
        title_font = OpenFont("LiberationSans", 30, 0);
        body_font = OpenFont("LiberationSans", 20, 0);
        new_game();
        return 0;
    }

    if (event_type == EVT_SHOW) {
        if (showing_scores)
            show_scoreboard();
        else if (game_over)
            render_message("GAME OVER", "Press OK for the scoreboard", "BACK: exit");
        else
            render_game();
        return 1;
    }

    if (event_type == EVT_REPAINT) {
        if (showing_scores)
            show_scoreboard();
        else if (game_over)
            render_message("GAME OVER", "Press OK for the scoreboard", "BACK: exit");
        else
            render_game();
        return 1;
    }

    if (event_type == EVT_KEYPRESS || event_type == EVT_KEYREPEAT) {
        if (param_one == KEY_BACK) {
            CloseApp();
            return 1;
        }

        if (showing_scores) {
            if (param_one == KEY_OK)
                new_game();
            return 1;
        }

        if (game_over) {
            if (param_one == KEY_OK) {
                showing_scores = true;
                show_scoreboard();
            }
            return 1;
        }

        if (param_one == KEY_UP)
            move_player(0, -1);
        else if (param_one == KEY_DOWN)
            move_player(0, 1);
        else if (param_one == KEY_LEFT)
            move_player(-1, 0);
        else if (param_one == KEY_RIGHT)
            move_player(1, 0);
        return 1;
    }

    return 0;
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    InkViewMain(main_handler);
    return 0;
}
