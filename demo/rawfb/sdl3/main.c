/* nuklear - public domain */
#define SDL_MAIN_USE_CALLBACKS
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

/* We can re-use various portable libc functions provided by SDL */
#define NK_ASSERT(condition)      SDL_assert(condition)
#define NK_MEMSET(dst, c, len)    SDL_memset(dst, c, len)
#define NK_MEMCPY(dst, src, len)  SDL_memcpy(dst, src, len)
#define NK_VSNPRINTF(s, n, f, a)  SDL_vsnprintf(s, n, f, a)

#define NK_INCLUDE_FIXED_TYPES
#define NK_INCLUDE_STANDARD_IO
#define NK_INCLUDE_STANDARD_VARARGS
#define NK_INCLUDE_DEFAULT_ALLOCATOR
#define NK_IMPLEMENTATION
#define NK_INCLUDE_FONT_BAKING
#define NK_INCLUDE_DEFAULT_FONT
#define NK_INCLUDE_SOFTWARE_FONT
#include "../../../nuklear.h"

/* nuklear_rawfb.h uses MIN and MAX; point them at SDL's versions */
#define MIN(a,b) SDL_min(a,b)
#define MAX(a,b) SDL_max(a,b)
#define NK_RAWFB_IMPLEMENTATION
#include "../nuklear_rawfb.h"

#define WINDOW_WIDTH 1200
#define WINDOW_HEIGHT 800

/* ===============================================================
 *
 *                          EXAMPLE
 *
 * ===============================================================*/
/* These are some code examples to provide a small overview of what can be
 * done with this library. To try out an example uncomment the defines */
/*#define INCLUDE_ALL */
/*#define INCLUDE_STYLE */
/*#define INCLUDE_CALCULATOR */
/*#define INCLUDE_CANVAS */
#define INCLUDE_OVERVIEW
/*#define INCLUDE_CONFIGURATOR */
/*#define INCLUDE_NODE_EDITOR */

#ifdef INCLUDE_ALL
  #define INCLUDE_STYLE
  #define INCLUDE_CALCULATOR
  #define INCLUDE_CANVAS
  #define INCLUDE_OVERVIEW
  #define INCLUDE_CONFIGURATOR
  #define INCLUDE_NODE_EDITOR
#endif

#ifdef INCLUDE_STYLE
  #include "../../common/style.c"
#endif
#ifdef INCLUDE_CALCULATOR
  #include "../../common/calculator.c"
#endif
#ifdef INCLUDE_CANVAS
  #include "../../common/canvas.c"
#endif
#ifdef INCLUDE_OVERVIEW
  #include "../../common/overview.c"
#endif
#ifdef INCLUDE_CONFIGURATOR
  #include "../../common/style_configurator.c"
#endif
#ifdef INCLUDE_NODE_EDITOR
  #include "../../common/node_editor.c"
#endif

/* ===============================================================
 *
 *                          DEMO
 *
 * ===============================================================*/

/* The framebuffer Nuklear draws into, and the texture used to show it. */
struct framebuffer {
    SDL_Surface *surface;
    SDL_Texture *texture;
    struct rawfb_pl pl;
};

struct nk_sdl_app {
    SDL_Window *window;
    SDL_Renderer *renderer;
    struct framebuffer fb;
    struct rawfb_context *rawfb;
    struct nk_context *ctx;
    struct nk_colorf bg;
    nk_bool edit_was_active;
    nk_bool insert_toggle;
    unsigned char font_tex[512 * 512];
};

static SDL_AppResult
nk_sdl_fail(void)
{
    SDL_LogError(SDL_LOG_CATEGORY_CUSTOM, "Error: %s", SDL_GetError());
    return SDL_APP_FAILURE;
}

static nk_bool
framebuffer_create(struct framebuffer *fb, SDL_Renderer *renderer, int w, int h)
{
    const SDL_PixelFormatDetails *details;

    fb->surface = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_ARGB8888);
    if (!fb->surface) return nk_false;

    fb->texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
        SDL_TEXTUREACCESS_STREAMING, w, h);
    if (!fb->texture) {
        SDL_DestroySurface(fb->surface);
        fb->surface = NULL;
        return nk_false;
    }
    SDL_SetTextureBlendMode(fb->texture, SDL_BLENDMODE_NONE);

    details = SDL_GetPixelFormatDetails(fb->surface->format);
    fb->pl.bytesPerPixel = details->bytes_per_pixel;
    fb->pl.rshift = details->Rshift;
    fb->pl.gshift = details->Gshift;
    fb->pl.bshift = details->Bshift;
    fb->pl.ashift = details->Ashift;
    fb->pl.rloss = (unsigned char)(8 - details->Rbits);
    fb->pl.gloss = (unsigned char)(8 - details->Gbits);
    fb->pl.bloss = (unsigned char)(8 - details->Bbits);
    fb->pl.aloss = (unsigned char)(8 - details->Abits);
    return nk_true;
}

static void
framebuffer_destroy(struct framebuffer *fb)
{
    SDL_DestroyTexture(fb->texture);
    SDL_DestroySurface(fb->surface);
    fb->texture = NULL;
    fb->surface = NULL;
}

/* Only ask SDL for text input while an edit widget is active,
 * so on-screen keyboards and IMEs show up at the right time. */
static void
nk_sdl_update_TextInput(struct nk_sdl_app *app)
{
    struct nk_context *ctx = app->ctx;
    nk_bool active;

    /* Popups take higher priority because they block any incoming input. */
    if (!ctx->active)
        active = nk_false;
    else if (ctx->active->popup.win)
        active = ctx->active->popup.win->edit.active || ctx->active->popup.win->property.active;
    else
        active = ctx->active->edit.active || ctx->active->property.active;

    if (active != app->edit_was_active) {
        if (active) SDL_StartTextInput(app->window);
        else SDL_StopTextInput(app->window);
        app->edit_was_active = active;
    }
}

static void
nk_sdl_handle_key(struct nk_sdl_app *app, const SDL_KeyboardEvent *key)
{
    struct nk_context *ctx = app->ctx;
    nk_bool down = key->down;
    nk_bool ctrl_down = (key->mod & SDL_KMOD_CTRL) != 0;

    switch (key->key) {
        case SDLK_RSHIFT: /* RSHIFT & LSHIFT share same routine */
        case SDLK_LSHIFT:    nk_input_key(ctx, NK_KEY_SHIFT, down); break;
        case SDLK_RCTRL:
        case SDLK_LCTRL:     nk_input_key(ctx, NK_KEY_CTRL, down); break;
        case SDLK_DELETE:    nk_input_key(ctx, NK_KEY_DEL, down); break;
        case SDLK_KP_ENTER:
        case SDLK_RETURN:    nk_input_key(ctx, NK_KEY_ENTER, down); break;
        case SDLK_TAB:       nk_input_key(ctx, NK_KEY_TAB, down); break;
        case SDLK_BACKSPACE: nk_input_key(ctx, NK_KEY_BACKSPACE, down); break;
        case SDLK_HOME:      nk_input_key(ctx, NK_KEY_TEXT_START, down);
                             nk_input_key(ctx, NK_KEY_SCROLL_START, down); break;
        case SDLK_END:       nk_input_key(ctx, NK_KEY_TEXT_END, down);
                             nk_input_key(ctx, NK_KEY_SCROLL_END, down); break;
        case SDLK_PAGEDOWN:  nk_input_key(ctx, NK_KEY_SCROLL_DOWN, down); break;
        case SDLK_PAGEUP:    nk_input_key(ctx, NK_KEY_SCROLL_UP, down); break;
        case SDLK_A:         nk_input_key(ctx, NK_KEY_TEXT_SELECT_ALL, down && ctrl_down); break;
        case SDLK_Z:         nk_input_key(ctx, NK_KEY_TEXT_UNDO, down && ctrl_down); break;
        case SDLK_R:         nk_input_key(ctx, NK_KEY_TEXT_REDO, down && ctrl_down); break;
        case SDLK_B:         nk_input_key(ctx, NK_KEY_TEXT_LINE_START, down && ctrl_down); break;
        case SDLK_E:         nk_input_key(ctx, NK_KEY_TEXT_LINE_END, down && ctrl_down); break;
        case SDLK_UP:        nk_input_key(ctx, NK_KEY_UP, down); break;
        case SDLK_DOWN:      nk_input_key(ctx, NK_KEY_DOWN, down); break;
        case SDLK_ESCAPE:    nk_input_key(ctx, NK_KEY_TEXT_RESET_MODE, down); break;
        case SDLK_INSERT:
            if (down) app->insert_toggle = !app->insert_toggle;
            if (app->insert_toggle)
                nk_input_key(ctx, NK_KEY_TEXT_INSERT_MODE, down);
            else
                nk_input_key(ctx, NK_KEY_TEXT_REPLACE_MODE, down);
            break;
        case SDLK_LEFT:
            if (ctrl_down)
                nk_input_key(ctx, NK_KEY_TEXT_WORD_LEFT, down);
            else
                nk_input_key(ctx, NK_KEY_LEFT, down);
            break;
        case SDLK_RIGHT:
            if (ctrl_down)
                nk_input_key(ctx, NK_KEY_TEXT_WORD_RIGHT, down);
            else
                nk_input_key(ctx, NK_KEY_RIGHT, down);
            break;
        default: break;
    }
}

static void
nk_sdl_handle_button(struct nk_context *ctx, const SDL_MouseButtonEvent *button)
{
    int x = (int)button->x;
    int y = (int)button->y;
    nk_bool down = button->down;

    switch (button->button) {
        case SDL_BUTTON_LEFT:
            if (button->clicks > 1)
                nk_input_button(ctx, NK_BUTTON_DOUBLE, x, y, down);
            nk_input_button(ctx, NK_BUTTON_LEFT, x, y, down);
            break;
        case SDL_BUTTON_MIDDLE: nk_input_button(ctx, NK_BUTTON_MIDDLE, x, y, down); break;
        case SDL_BUTTON_RIGHT:  nk_input_button(ctx, NK_BUTTON_RIGHT, x, y, down); break;
        case SDL_BUTTON_X1:     nk_input_button(ctx, NK_BUTTON_X1, x, y, down); break;
        case SDL_BUTTON_X2:     nk_input_button(ctx, NK_BUTTON_X2, x, y, down); break;
        default: break;
    }
}

SDL_AppResult
SDL_AppInit(void **appstate, int argc, char *argv[])
{
    struct nk_sdl_app *app;
    NK_UNUSED(argc);
    NK_UNUSED(argv);

    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) {
        return nk_sdl_fail();
    }

    app = (struct nk_sdl_app*)SDL_calloc(1, sizeof(*app));
    if (app == NULL) {
        return nk_sdl_fail();
    }

    if (!SDL_CreateWindowAndRenderer("Nuklear: SDL3 rawfb", WINDOW_WIDTH, WINDOW_HEIGHT, SDL_WINDOW_RESIZABLE, &app->window, &app->renderer)) {
        SDL_free(app);
        return nk_sdl_fail();
    }
    /* from here on SDL_AppQuit() cleans up after any failure */
    *appstate = app;

    if (!SDL_SetRenderVSync(app->renderer, 1)) {
        SDL_LogError(SDL_LOG_CATEGORY_CUSTOM, "SDL_SetRenderVSync failed: %s", SDL_GetError());
    }

    app->bg.r = 0.10f;
    app->bg.g = 0.18f;
    app->bg.b = 0.24f;
    app->bg.a = 1.0f;

    if (!framebuffer_create(&app->fb, app->renderer, WINDOW_WIDTH, WINDOW_HEIGHT)) {
        return nk_sdl_fail();
    }

    app->rawfb = nk_rawfb_init(app->fb.surface->pixels, app->font_tex,
        (unsigned int)app->fb.surface->w, (unsigned int)app->fb.surface->h,
        (unsigned int)app->fb.surface->pitch, app->fb.pl);
    if (!app->rawfb) {
        SDL_LogError(SDL_LOG_CATEGORY_CUSTOM, "nk_rawfb_init failed");
        return SDL_APP_FAILURE;
    }
    app->ctx = &app->rawfb->ctx;

    nk_input_begin(app->ctx);

    return SDL_APP_CONTINUE;
}

SDL_AppResult
SDL_AppEvent(void *appstate, SDL_Event *event)
{
    struct nk_sdl_app *app = (struct nk_sdl_app*)appstate;
    struct nk_context *ctx = app->ctx;

    switch (event->type) {
        case SDL_EVENT_QUIT:
            return SDL_APP_SUCCESS;
        case SDL_EVENT_KEY_UP: /* KEYUP & KEYDOWN share same routine */
        case SDL_EVENT_KEY_DOWN:
            if (event->key.down && event->key.key == SDLK_Q && event->key.mod & SDL_KMOD_CTRL) {
                return SDL_APP_SUCCESS;
            }
            nk_sdl_handle_key(app, &event->key);
            break;
        case SDL_EVENT_MOUSE_BUTTON_UP: /* MOUSEBUTTONUP & MOUSEBUTTONDOWN share same routine */
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            nk_sdl_handle_button(ctx, &event->button);
            break;
        case SDL_EVENT_MOUSE_MOTION:
            nk_input_motion(ctx, (int)event->motion.x, (int)event->motion.y);
            break;
        case SDL_EVENT_MOUSE_WHEEL:
            nk_input_scroll(ctx, nk_vec2(event->wheel.x, event->wheel.y));
            break;
        case SDL_EVENT_TEXT_INPUT:
            {
                /* the text can hold several UTF-8 characters */
                const char *text = event->text.text;
                int len = (int)SDL_strlen(text);
                while (len > 0) {
                    nk_rune unicode;
                    int glyph_len = nk_utf_decode(text, &unicode, len);
                    if (!glyph_len) break;
                    nk_input_unicode(ctx, unicode);
                    text += glyph_len;
                    len -= glyph_len;
                }
            }
            break;
        case SDL_EVENT_WINDOW_RESIZED:
            {
                /* the framebuffer always matches the window size */
                struct framebuffer resized;
                if (event->window.data1 > 0 && event->window.data2 > 0 &&
                    framebuffer_create(&resized, app->renderer, event->window.data1, event->window.data2)) {
                    framebuffer_destroy(&app->fb);
                    app->fb = resized;
                    nk_rawfb_resize_fb(app->rawfb, app->fb.surface->pixels,
                        (unsigned int)app->fb.surface->w, (unsigned int)app->fb.surface->h,
                        (unsigned int)app->fb.surface->pitch, app->fb.pl);
                }
            }
            break;
        default: break;
    }

    return SDL_APP_CONTINUE;
}

SDL_AppResult
SDL_AppIterate(void *appstate)
{
    struct nk_sdl_app *app = (struct nk_sdl_app*)appstate;
    struct nk_context *ctx = app->ctx;

#ifdef INCLUDE_CONFIGURATOR
    static struct nk_color color_table[NK_COLOR_COUNT];
    static nk_bool color_table_ready = nk_false;
    if (!color_table_ready) {
        NK_MEMCPY(color_table, nk_default_color_style, sizeof(color_table));
        color_table_ready = nk_true;
    }
#endif

    nk_input_end(ctx);

    /* GUI */
    if (nk_begin(ctx, "Demo", nk_rect(50, 50, 230, 250),
        NK_WINDOW_BORDER|NK_WINDOW_MOVABLE|NK_WINDOW_SCALABLE|
        NK_WINDOW_MINIMIZABLE|NK_WINDOW_TITLE))
    {
        enum {EASY, HARD};
        static int op = EASY;
        static int property = 20;

        nk_layout_row_static(ctx, 30, 80, 1);
        if (nk_button_label(ctx, "button")) {
            SDL_Log("button pressed");
        }
        nk_layout_row_dynamic(ctx, 30, 2);
        if (nk_option_label(ctx, "easy", op == EASY)) op = EASY;
        if (nk_option_label(ctx, "hard", op == HARD)) op = HARD;
        nk_layout_row_dynamic(ctx, 25, 1);
        nk_property_int(ctx, "Compression:", 0, &property, 1000, 1, 1);

        nk_layout_row_dynamic(ctx, 20, 1);
        nk_label(ctx, "background:", NK_TEXT_LEFT);
        nk_layout_row_dynamic(ctx, 25, 1);
        if (nk_combo_begin_color(ctx, nk_rgb_cf(app->bg), nk_vec2(nk_widget_width(ctx),400))) {
            nk_layout_row_dynamic(ctx, 120, 1);
            app->bg = nk_color_picker(ctx, app->bg, NK_RGB);
            nk_layout_row_dynamic(ctx, 25, 1);
            app->bg.r = nk_propertyf(ctx, "#R:", 0, app->bg.r, 1.0f, 0.01f,0.005f);
            app->bg.g = nk_propertyf(ctx, "#G:", 0, app->bg.g, 1.0f, 0.01f,0.005f);
            app->bg.b = nk_propertyf(ctx, "#B:", 0, app->bg.b, 1.0f, 0.01f,0.005f);
            nk_combo_end(ctx);
        }
    }
    nk_end(ctx);

    /* -------------- EXAMPLES ---------------- */
    #ifdef INCLUDE_CALCULATOR
        calculator(ctx);
    #endif
    #ifdef INCLUDE_CANVAS
        canvas(ctx);
    #endif
    #ifdef INCLUDE_OVERVIEW
        overview(ctx);
    #endif
    #ifdef INCLUDE_CONFIGURATOR
        style_configurator(ctx, color_table);
    #endif
    #ifdef INCLUDE_NODE_EDITOR
        node_editor(ctx);
    #endif
    /* ----------------------------------------- */

    nk_sdl_update_TextInput(app);

    /* Nuklear draws into the surface's pixels, then we show them through the texture */
    nk_rawfb_render(app->rawfb, nk_rgb_cf(app->bg), 1);
    SDL_UpdateTexture(app->fb.texture, NULL, app->fb.surface->pixels, app->fb.surface->pitch);
    SDL_RenderTexture(app->renderer, app->fb.texture, NULL, NULL);
    SDL_RenderPresent(app->renderer);

    nk_input_begin(ctx);
    return SDL_APP_CONTINUE;
}

void
SDL_AppQuit(void *appstate, SDL_AppResult result)
{
    struct nk_sdl_app *app = (struct nk_sdl_app*)appstate;
    NK_UNUSED(result);

    if (app) {
        if (app->rawfb) {
            nk_input_end(app->ctx);
            nk_rawfb_shutdown(app->rawfb);
        }
        framebuffer_destroy(&app->fb);
        SDL_DestroyRenderer(app->renderer);
        SDL_DestroyWindow(app->window);
        SDL_free(app);
    }
}
