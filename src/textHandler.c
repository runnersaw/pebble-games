#include <pebble.h>
#include "pebble-games.h"
#include "textHandler.h"

static ScrollLayer *s_instruction_scroll_layer;
static TextLayer *s_instruction_text_layer;
static Window *s_instruction_window;

static char *instruction_text_ptr;
static short instruction_type;

static ResHandle get_resource_handle(short game) {
  switch (game) {
    case BLACKJACK:
      return resource_get_handle(RESOURCE_ID_BLACKJACK_INSTRUCTIONS);
    case TWO048:
      return resource_get_handle(RESOURCE_ID_TWO048_INSTRUCTIONS);
    case FOOD:
      return resource_get_handle(RESOURCE_ID_FOOD_INSTRUCTIONS);
    case TENNIS:
      return resource_get_handle(RESOURCE_ID_TENNIS_INSTRUCTIONS);
    case SOLITAIRE:
      return resource_get_handle(RESOURCE_ID_SOLITAIRE_INSTRUCTIONS);
    case ABOUT:
      return resource_get_handle(RESOURCE_ID_PEBB_GAMES_ABOUT);
    #ifdef CHESS
    case CHESS:
      return resource_get_handle(RESOURCE_ID_CHESS_INSTRUCTIONS);
    #endif
    #ifdef DECRYPT
    case DECRYPT:
      return resource_get_handle(RESOURCE_ID_DECRYPT_INSTRUCTIONS);
    #endif
  }
  return resource_get_handle(RESOURCE_ID_PEBB_GAMES_ABOUT);
}

void instruction_window_load(Window *window) {
  ResHandle rh = get_resource_handle(instruction_type);
  size_t res_size = resource_size(rh);

  // allocate text holder with space for trailing null terminator
  instruction_text_ptr = malloc(res_size + 1);
  if (instruction_text_ptr) {
    size_t loaded = resource_load(rh, (uint8_t *)instruction_text_ptr, res_size);
    instruction_text_ptr[loaded] = '\0';
  }

  // get bounds of the window
  Layer *window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(window_layer);

  // create layers
  s_instruction_scroll_layer = scroll_layer_create(bounds);
  s_instruction_text_layer = text_layer_create(GRect(0, 0, bounds.size.w, 2000));

  // setup scroll view
  scroll_layer_set_click_config_onto_window(s_instruction_scroll_layer, window);

  // setup text view
  text_layer_set_text(s_instruction_text_layer, instruction_text_ptr ? instruction_text_ptr : "");
  text_layer_set_text_alignment(s_instruction_text_layer, GTextAlignmentCenter);
  text_layer_set_overflow_mode(s_instruction_text_layer, GTextOverflowModeWordWrap);

  // add children before measuring content size (required for round text flow)
  scroll_layer_add_child(s_instruction_scroll_layer, text_layer_get_layer(s_instruction_text_layer));
  layer_add_child(window_layer, scroll_layer_get_layer(s_instruction_scroll_layer));

  #if defined(PBL_ROUND)
    text_layer_enable_screen_text_flow_and_paging(s_instruction_text_layer, 15);
    scroll_layer_set_paging(s_instruction_scroll_layer, true);
  #endif

  GSize content_size = text_layer_get_content_size(s_instruction_text_layer);
  int16_t content_h = content_size.h + 16;
  if (content_h < bounds.size.h) {
    content_h = bounds.size.h;
  }
  text_layer_set_size(s_instruction_text_layer, GSize(bounds.size.w, content_h));
  scroll_layer_set_content_size(s_instruction_scroll_layer, GSize(bounds.size.w, content_h));
  scroll_layer_set_content_offset(s_instruction_scroll_layer, GPoint(0, 0), false);
}

void instruction_window_unload(Window *window) {
  scroll_layer_destroy(s_instruction_scroll_layer);
  text_layer_destroy(s_instruction_text_layer);
  free(instruction_text_ptr);
  instruction_text_ptr = NULL;
  window_destroy(s_instruction_window);
  s_instruction_window = NULL;
}

void text_init(short game) {
  // Create main Window element and assign to pointer
  instruction_type = game;
  s_instruction_window = window_create();

  // Set handlers to manage the elements inside the Window
  window_set_window_handlers(s_instruction_window, (WindowHandlers) {
    .load = instruction_window_load,
    .unload = instruction_window_unload
  });

  // Show the Window on the watch, with animated=true
  window_stack_push(s_instruction_window, true);
}