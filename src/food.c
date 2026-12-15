#include <pebble.h>
#include "pebble-games.h"
#include "food.h"
  
#define RIGHT 0
#define UP 1
#define LEFT 2
#define DOWN 3
  
#define DIRECTION_RIGHT -1
#define DIRECTION_LEFT 1

#define MOVE_LENGTH 1
#define TIMEOUT 200

#if defined(PBL_ROUND)
  #define FRAME_WIDTH 120
  #define BORDER 90-FRAME_WIDTH/2
#else
  #define FRAME_WIDTH 120
  #define BORDER 72-FRAME_WIDTH/2
#endif
  
#define GRID_SIZE 20
#define MAX_PLAYER_LENGTH 99
  
#define BOX_WIDTH FRAME_WIDTH/GRID_SIZE
  
static Window *s_food_window;
static Layer *s_food_layer;

static AppTimer *timer;

static short *x_pos;
static short *y_pos;
static short length = 1;
static short direction = RIGHT;
static short paused = 0;
static short turned = 0;
static short food_x = 12;
static short food_y = 15;

static void cancel_timer(void) {
  if (timer) {
    app_timer_cancel(timer);
    timer = NULL;
  }
}

static short check_if_in_player(int x, int y, int start) {
  short l;
  for (l=start;l<MAX_PLAYER_LENGTH && x_pos[l]>-1;l++) {
    if (x==x_pos[l] && y==y_pos[l]) {
      return 1;
    }
  }
  return 0;
}

static void generate_food(void) {
  for (int attempt = 0; attempt < 64; attempt++) {
    short fx = rand() % GRID_SIZE;
    short fy = rand() % GRID_SIZE;
    if (check_if_in_player(fx, fy, 0) == 0) {
      food_x = fx;
      food_y = fy;
      return;
    }
  }
  for (short fy = 0; fy < GRID_SIZE; fy++) {
    for (short fx = 0; fx < GRID_SIZE; fx++) {
      if (check_if_in_player(fx, fy, 0) == 0) {
        food_x = fx;
        food_y = fy;
        return;
      }
    }
  }
}

static void init_xy() {
  short j;
  for (j=0;j<MAX_PLAYER_LENGTH;j++) {
    *(x_pos+j) = -1;
    *(y_pos+j) = -1; 
  }
  x_pos[0] = GRID_SIZE/2;
  y_pos[0] = GRID_SIZE/2;
}

static void end_game(void) {
  cancel_timer();
  paused = 2;  
}

static void check_end_game() {
  if (x_pos[0]<0 || x_pos[0]>=GRID_SIZE || y_pos[0]<0 || y_pos[0]>=GRID_SIZE) {
    end_game();
  } else if (check_if_in_player(x_pos[0], y_pos[0], 1) == 1) {
    end_game();
  }
}

static void move() {
  short captured = 0;
  short temp_x = x_pos[0];
  short temp_y = y_pos[0];
  if (direction == RIGHT) {
    temp_x += MOVE_LENGTH;
  } else if (direction == DOWN) {
    temp_y += MOVE_LENGTH;
  } else if (direction == UP) {
    temp_y -= MOVE_LENGTH;
  } else if (direction == LEFT) {
    temp_x -= MOVE_LENGTH;
  }
  if (temp_x == food_x && temp_y == food_y) {
    captured = 1;
    generate_food();
  } else {
    captured = 0;
  }
  short i;
  if (captured == 1 && length < MAX_PLAYER_LENGTH) {
    x_pos[length] = x_pos[length-1];
    y_pos[length] = y_pos[length-1];
  }
  for (i=length-1;i>0;i--) {
    x_pos[i] = x_pos[i-1];
    y_pos[i] = y_pos[i-1];
  }
  x_pos[0] = temp_x;
  y_pos[0] = temp_y;
  if (captured == 1 && length < MAX_PLAYER_LENGTH) {
    length += 1;
  }
  check_end_game();
  turned = 0;
}

static void move_with_timer(void *data) {
  timer = NULL;
  move();
  layer_mark_dirty(s_food_layer);
  if (paused == 0) {
    timer = app_timer_register(TIMEOUT, move_with_timer, NULL);
  }
}

static void turn(short direction_turned) {
  if (turned==0) {
    direction+=direction_turned;
    if (direction<0) {
      direction+=4;
    } else {
      direction = direction%4;
    }
  }
  turned=1;
}

static void reset(void) {
  cancel_timer();
  length = 1;
  init_xy();
  direction = RIGHT;
  paused = 0;
  turned = 0;
  generate_food();
  if (s_food_layer) {
    layer_mark_dirty(s_food_layer);
  }
  timer = app_timer_register(TIMEOUT, move_with_timer, NULL);
}

static void pause(void) {
  if (paused == 1) {
    timer = app_timer_register(TIMEOUT, move_with_timer, NULL);
    paused = 0;
  } else if (paused == 2) {
    reset();
  } else {
    cancel_timer();
    paused = 1;
  }
}

static void food_up_click_handler(ClickRecognizerRef recognizer, void *context) {
  turn(DIRECTION_LEFT);
}

static void food_select_click_handler(ClickRecognizerRef recognizer, void *context) {
  pause();
}

static void food_down_click_handler(ClickRecognizerRef recognizer, void *context) {
  turn(DIRECTION_RIGHT);
}

static void food_select_long_click_handler(ClickRecognizerRef recognizer, void *context) {
  reset();
}

static void food_back_click_handler(ClickRecognizerRef recognizer, void *context) {
  window_stack_pop(true);
}

static void food_config_provider(void *context) {
  // set click listeners
  window_single_click_subscribe(BUTTON_ID_UP, food_up_click_handler);
  window_single_click_subscribe(BUTTON_ID_SELECT, food_select_click_handler);
  window_single_click_subscribe(BUTTON_ID_DOWN, food_down_click_handler);
  window_single_click_subscribe(BUTTON_ID_BACK, food_back_click_handler);
  window_long_click_subscribe(BUTTON_ID_SELECT, 500, food_select_long_click_handler, NULL);
}

static void draw_food(Layer *layer, GContext *ctx) {
  // draw container
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_draw_rect(ctx, GRect(BORDER, BORDER, FRAME_WIDTH, FRAME_WIDTH));
  #if defined(PBL_COLOR)
    graphics_context_set_fill_color(ctx, GColorBrightGreen);
    graphics_fill_rect(ctx, GRect(BORDER, BORDER, FRAME_WIDTH, FRAME_WIDTH), 0, GCornerNone);
  #endif
    
  #if defined(PBL_COLOR)
    graphics_context_set_fill_color(ctx, GColorCobaltBlue);
  #else
    graphics_context_set_fill_color(ctx, GColorBlack);
  #endif
  int k;
  for (k=0;k<MAX_PLAYER_LENGTH && x_pos[k]>-1;k++) {
    graphics_fill_rect(ctx, GRect(x_pos[k]*BOX_WIDTH+BORDER, y_pos[k]*BOX_WIDTH+BORDER, BOX_WIDTH-1, BOX_WIDTH-1), 0, GCornerNone);
  }
  #if defined(PBL_COLOR)
    graphics_context_set_fill_color(ctx, GColorRed);
  #endif
  graphics_fill_rect(ctx, GRect(food_x*BOX_WIDTH+BORDER, food_y*BOX_WIDTH+BORDER, BOX_WIDTH-1, BOX_WIDTH-1), 0, GCornerNone);
  
  char score[3] = "  ";
  if (length>=10) {
    score[0] = (char)(((int)'0')+length/10);
  } else {
    score[0] = ' ';
  }
  score[1] = (char)(((int)'0')+length%10);
  
  graphics_context_set_text_color(ctx, GColorBlack);
  graphics_draw_text(ctx, score, fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD), GRect(BORDER,FRAME_WIDTH+BORDER,FRAME_WIDTH,20), GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  
  if (paused==2) {
    graphics_draw_text(ctx, "End", fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD), GRect(52,62,40,20), GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  }
}

static void food_window_load(Window *window) {  
  srand(time(NULL));
  x_pos=malloc(MAX_PLAYER_LENGTH*sizeof(short));
  y_pos=malloc(MAX_PLAYER_LENGTH*sizeof(short));

  Layer *window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_frame(window_layer);

  s_food_layer = layer_create(bounds);
  layer_set_update_proc(s_food_layer, draw_food);
  layer_add_child(window_get_root_layer(s_food_window), s_food_layer);
  
  window_set_click_config_provider(window, food_config_provider);
  reset();
}

static void food_window_unload(Window *window) {
  cancel_timer();
  free(x_pos);
  free(y_pos);
  x_pos = NULL;
  y_pos = NULL;
  layer_destroy(s_food_layer);
  s_food_layer = NULL;
  window_destroy(s_food_window);
  s_food_window = NULL;
}

void food_init() {  
  // Create main Window element and assign to pointer
  s_food_window = window_create();

  #if defined(PBL_COLOR)
    window_set_background_color(s_food_window, GColorIslamicGreen);
  #endif
  
  // Set handlers to manage the elements inside the Window
  window_set_window_handlers(s_food_window, (WindowHandlers) {
    .load = food_window_load,
    .unload = food_window_unload
  });

  // Show the Window on the watch, with animated=true
  window_stack_push(s_food_window, true);
}