#define _GNU_SOURCE
#include <assert.h>
#include <unistd.h>
#include "../src/runtime_pad.c"
#ifdef _WIN32
#define setenv(name, value, overwrite) _putenv_s(name, value)
#endif

static int capture;
static uint8_t mouse_axes[2]={128,128};
static uint32_t mouse_buttons;
static int native_mouse; /* NM-4: the verified camera adapter owns mouse motion */
int ps4gpu_native_mouse_active(void) { return native_mouse; }
static int blacksight; /* NM-5AB-R1: guest in its Blacksight aim camera */
int camera_mouse_to_stick(void) { return blacksight; }
/* NM-6-R3: the native camera has had no consumer for 0.25 s; the pad's ownership notes and discards. */
static int native_idle, stick_notes, discard_calls;
int camera_native_idle(void) { return native_idle; }
void camera_note_stick_owned(void) { stick_notes++; }
void ps4gpu_mouse_discard_motion(void) { discard_calls++; }
/* NM-5AB-R4A: the controller evidence each sample reports to the Aim Assist owner. */
static int claim_calls, last_claim_deflection, last_claim_pressed;
void aim_assist_note_controller(double now,int amount,int pressed) {
    (void)now; claim_calls++; last_claim_deflection=amount; last_claim_pressed=pressed;
}
/* NM-5C: the pointer decision the menu module returns for the next sample. */
static uint32_t menu_bits;
uint32_t runtime_menu_pad_step(int blocked) { return blocked ? 0 : menu_bits; }
void ps4gpu_mouse_sample(uint8_t axes[2],uint32_t *buttons) {
    memcpy(axes,mouse_axes,2); *buttons=mouse_buttons;
}
static int vibration_percent=100;
static uint16_t rumble_low, rumble_high;
int ps4gpu_overlay_captures_input(void) { return capture; }
int ps4gpu_vibration_percent(void) { return vibration_percent; }

static bool SDLCALL record_rumble(void *userdata, uint16_t low, uint16_t high) {
    (void)userdata;
    rumble_low=low;
    rumble_high=high;
    return true;
}
uintptr_t runtime_lookup(const RuntimeExport *table, size_t count, const char *name) {
    (void)table; (void)count; (void)name;
    return 0;
}

static void inject(const char *path, const char *tokens) {
    FILE *f=fopen(path,"w");
    assert(f);
    fputs(tokens,f);
    fclose(f);
    usleep(25000);
}
static PadData read_pad(void) {
    PadData d;
    assert(pad_read_state(1,&d)==0);
    return d;
}
/* One finger in the middle of the left (480) or right (1440) half of the touchpad. */
static int touch_at(const PadData *d, int x) {
    return d->touch_count==1 && d->touches[0].x==x && d->touches[0].y==471;
}
static void pump(void) { SDL_UpdateJoysticks(); SDL_UpdateGamepads(); }

int main(void) {
#ifdef _WIN32
    /* Without a console a failed assert opens a dialog and the test run waits on it. */
    _set_error_mode(_OUT_TO_STDERR);
#endif
    /* Native Windows has no /tmp; the working directory always exists. Empty counts as unset. */
    const char *tmp=getenv("TMPDIR");
    if (!tmp || !*tmp) tmp=getenv("TEMP");
    if (!tmp || !*tmp) tmp=".";
    char path[1024];
    snprintf(path,sizeof(path),"%s/order1886-pad-test-XXXXXX",tmp);
    int fd=mkstemp(path);
    assert(fd>=0);
    close(fd);
    setenv("ORDER1886_PAD_FILE",path,1);
    setenv("SDL_VIDEODRIVER","dummy",1);
    /* Only the virtual test controller is a gamepad, whatever is plugged in. */
    SDL_SetHint(SDL_HINT_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT,"0x1d50/0x6189");
    assert(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMEPAD));
    assert(pad_init()==0 && pad_open(1,0,0,NULL)==1);

    /* Synthetic clicks have no engine-specific delay, tail, or shoulder-button chord. */
    inject(path,"cross l3 touchpad_left");
    PadData data=read_pad();
    assert((data.buttons & (BTN_CROSS|BTN_L3|BTN_TOUCHPAD))==(BTN_CROSS|BTN_L3|BTN_TOUCHPAD));
    assert(touch_at(&data,480));
    inject(path,"");
    data=read_pad();
    assert(data.buttons==0 && data.touch_count==0);
    inject(path,"l1 touchpad_right");
    data=read_pad();
    assert((data.buttons & (BTN_L1|BTN_TOUCHPAD))==(BTN_L1|BTN_TOUCHPAD));
    assert(touch_at(&data,1440));
    capture=1;
    data=read_pad();
    assert(data.buttons==0 && data.touch_count==0);
    capture=0;
    data=read_pad();
    assert(data.buttons==0 && data.touch_count==0);
    inject(path,"");
    data=read_pad();
    inject(path,"touchpad_right");
    data=read_pad();
    assert((data.buttons & BTN_TOUCHPAD) && touch_at(&data,1440));
    inject(path,"");
    data=read_pad();
    assert(data.buttons==0 && data.touch_count==0);

    SDL_VirtualJoystickTouchpadDesc touch={.nfingers=2};
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type=SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes=SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons=SDL_GAMEPAD_BUTTON_COUNT;
    desc.button_mask=(1u<<SDL_GAMEPAD_BUTTON_COUNT)-1;
    desc.axis_mask=(1u<<SDL_GAMEPAD_AXIS_COUNT)-1;
    desc.name="order1886 test controller";
    desc.vendor_id=0x1d50;
    desc.product_id=0x6189;
    desc.ntouchpads=1;
    desc.touchpads=&touch;
    desc.Rumble=record_rumble;
    SDL_JoystickID id=SDL_AttachVirtualJoystick(&desc);
    assert(id!=0);
    SDL_Joystick *joystick=SDL_OpenJoystick(id);
    assert(joystick);
    /* A real touchpad: the fingers and the click go to the game as they are. */
    assert(SDL_SetJoystickVirtualTouchpad(joystick,0,0,true,0.75f,0.5f,1.0f));
    assert(SDL_SetJoystickVirtualTouchpad(joystick,0,1,true,0.25f,1.0f,1.0f));
    assert(SDL_SetJoystickVirtualButton(joystick,SDL_GAMEPAD_BUTTON_TOUCHPAD,true));
    pump();
    data=read_pad();
    assert(gamepad && data.touch_count==2 && (data.buttons & BTN_TOUCHPAD));
    const uint8_t motors[]={255,128};
    assert(pad_vibration(1,motors)==0);
    assert(rumble_low==65535 && rumble_high==32896);
    vibration_percent=50;
    assert(pad_vibration(1,motors)==0);
    assert(rumble_low==32767 && rumble_high==16448);
    vibration_percent=0;
    assert(pad_vibration(1,motors)==0);
    assert(rumble_low==0 && rumble_high==0);
    vibration_percent=100;
    assert(data.touches[0].x==1439 && data.touches[0].y==471 && data.touches[0].id==0);
    assert(data.touches[1].x==480 && data.touches[1].y==942 && data.touches[1].id==1);
    capture=1;
    data=read_pad();
    assert(data.touch_count==0 && data.buttons==0);
    capture=0;
    /* A physical button does not invent a finger or delay release. */
    assert(SDL_SetJoystickVirtualTouchpad(joystick,0,0,false,0,0,0));
    assert(SDL_SetJoystickVirtualTouchpad(joystick,0,1,false,0,0,0));
    assert(SDL_SetJoystickVirtualButton(joystick,SDL_GAMEPAD_BUTTON_TOUCHPAD,false));
    pump();
    data=read_pad();
    assert(data.buttons==0 && data.touch_count==0);
    assert(SDL_SetJoystickVirtualButton(joystick,SDL_GAMEPAD_BUTTON_TOUCHPAD,true));
    pump();
    data=read_pad();
    assert((data.buttons & BTN_TOUCHPAD) && data.touch_count==0);
    assert(SDL_SetJoystickVirtualButton(joystick,SDL_GAMEPAD_BUTTON_TOUCHPAD,false));
    assert(SDL_SetJoystickVirtualButton(joystick,SDL_GAMEPAD_BUTTON_BACK,true));
    assert(SDL_SetJoystickVirtualButton(joystick,SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,true));
    pump();
    data=read_pad();
    assert((data.buttons & (BTN_L1|BTN_TOUCHPAD))==(BTN_L1|BTN_TOUCHPAD));
    assert(touch_at(&data,1440));
    assert(SDL_SetJoystickVirtualButton(joystick,SDL_GAMEPAD_BUTTON_BACK,false));
    assert(SDL_SetJoystickVirtualButton(joystick,SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,false));
    pump();
    data=read_pad();
    assert(data.buttons==0 && data.touch_count==0);
    ButtonMap original_map=pad_map;
    assert(apply_button_map(&pad_map,"cross=b,circle=none,l2=none",false)==3);
    assert(SDL_SetJoystickVirtualButton(joystick,SDL_GAMEPAD_BUTTON_EAST,true));
    pump();
    data=read_pad();
    assert((data.buttons & (BTN_CROSS|BTN_CIRCLE))==BTN_CROSS);
    assert(SDL_SetJoystickVirtualButton(joystick,SDL_GAMEPAD_BUTTON_EAST,false));
    assert(SDL_SetJoystickVirtualButton(joystick,SDL_GAMEPAD_BUTTON_SOUTH,true));
    pump();
    data=read_pad();
    assert((data.buttons & (BTN_CROSS|BTN_CIRCLE))==0);
    assert(SDL_SetJoystickVirtualButton(joystick,SDL_GAMEPAD_BUTTON_SOUTH,false));
    assert(SDL_SetJoystickVirtualAxis(joystick,SDL_GAMEPAD_AXIS_LEFT_TRIGGER,32767));
    pump();
    data=read_pad();
    assert((data.buttons & BTN_L2) && data.l2==255);
    assert(SDL_SetJoystickVirtualAxis(joystick,SDL_GAMEPAD_AXIS_LEFT_TRIGGER,0));
    pad_map=original_map;
    pump();
    mouse_axes[0]=200;
    mouse_buttons=3;
    data=read_pad();
    assert(data.right_x==200 && data.l2==255 && data.r2==255);
    assert((data.buttons & (BTN_L2|BTN_R2))==(BTN_L2|BTN_R2));
    assert(SDL_SetJoystickVirtualAxis(joystick,SDL_GAMEPAD_AXIS_RIGHTX,-32768));
    pump();
    data=read_pad();
    assert(data.right_x==0);
    /* NM-4 input ownership: while native mouse look is active the mouse no longer feeds the
     * virtual right stick, the physical stick keeps working and the mouse buttons keep L2/R2. */
    assert(SDL_SetJoystickVirtualAxis(joystick,SDL_GAMEPAD_AXIS_RIGHTX,0));
    pump();
    native_mouse=1;
    data=read_pad();
    assert(data.right_x==128 && data.l2==255 && data.r2==255);
    /* NM-5AB-R1: during Blacksight the mouse drives the stick again (the guest turns only from it),
     * and stops the moment the hand-off ends. */
    blacksight=1;
    data=read_pad();
    assert(data.right_x==200 && data.l2==255 && data.r2==255);
    blacksight=0;
    data=read_pad();
    assert(data.right_x==128);
    /* NM-6-R3 BUG-01: while the native camera has no consumer the mouse feeds the stick as in Legacy.
     * Every stick sample under Native notes stick ownership (the adapter then discards that motion);
     * each stick-ownership period starts from a cleared sample (one discard per period). */
    stick_notes=0; discard_calls=0;
    data=read_pad();
    assert(data.right_x==128 && stick_notes==0 && discard_calls==0);
    native_idle=1;
    data=read_pad();
    assert(data.right_x==200 && data.l2==255 && data.r2==255 && stick_notes==1 && discard_calls==1);
    assert(last_claim_deflection==0 && !last_claim_pressed); /* never controller evidence */
    data=read_pad();
    assert(data.right_x==200 && stick_notes==2 && discard_calls==1);
    native_idle=0;
    data=read_pad();
    assert(data.right_x==128 && stick_notes==2 && discard_calls==1);
    native_idle=1;
    data=read_pad();
    assert(data.right_x==200 && stick_notes==3 && discard_calls==2);
    blacksight=1; /* Blacksight within the same period: still one period */
    data=read_pad();
    assert(data.right_x==200 && stick_notes==4 && discard_calls==2);
    blacksight=0;
    assert(SDL_SetJoystickVirtualAxis(joystick,SDL_GAMEPAD_AXIS_RIGHTX,-32768));
    pump();
    data=read_pad();
    assert(data.right_x==0 && last_claim_deflection==128); /* the physical stick deflects more and claims */
    assert(SDL_SetJoystickVirtualAxis(joystick,SDL_GAMEPAD_AXIS_RIGHTX,0));
    pump();
    capture=1; /* F1 holds the pad neutral: no stick, no ownership note */
    data=read_pad();
    assert(data.right_x==128 && stick_notes==5);
    capture=0;
    native_mouse=0; /* Legacy: the mouse is always on the stick, never noted or discarded */
    data=read_pad();
    assert(data.right_x==200 && stick_notes==5 && discard_calls==2);
    native_mouse=1;
    native_idle=0;
    data=read_pad();
    assert(data.right_x==128);
    assert(SDL_SetJoystickVirtualAxis(joystick,SDL_GAMEPAD_AXIS_RIGHTX,-32768));
    pump();
    data=read_pad();
    assert(data.right_x==0);
    native_mouse=0;
    data=read_pad();
    assert(data.right_x==0);
    assert(SDL_SetJoystickVirtualAxis(joystick,SDL_GAMEPAD_AXIS_RIGHTX,0));
    pump();
    data=read_pad();
    assert(data.right_x==200); /* legacy mouse-to-stick path back once native is off */
    /* NM-5AB-R4A Aim Assist ownership: only the physical (or scripted) pad is controller evidence;
     * the mouse driving the virtual stick and the mouse buttons (L2/R2) are not. */
    assert(data.r2==255 && last_claim_deflection==0 && !last_claim_pressed);
    assert(SDL_SetJoystickVirtualAxis(joystick,SDL_GAMEPAD_AXIS_LEFTX,-32768));
    pump();
    data=read_pad();
    assert(last_claim_deflection==128 && !last_claim_pressed);
    assert(SDL_SetJoystickVirtualAxis(joystick,SDL_GAMEPAD_AXIS_LEFTX,0));
    assert(SDL_SetJoystickVirtualAxis(joystick,SDL_GAMEPAD_AXIS_RIGHT_TRIGGER,32767));
    pump();
    data=read_pad();
    assert(last_claim_deflection==0 && last_claim_pressed);
    assert(SDL_SetJoystickVirtualAxis(joystick,SDL_GAMEPAD_AXIS_RIGHT_TRIGGER,0));
    assert(SDL_SetJoystickVirtualButton(joystick,SDL_GAMEPAD_BUTTON_SOUTH,true));
    pump();
    data=read_pad();
    assert(last_claim_pressed);
    assert(SDL_SetJoystickVirtualButton(joystick,SDL_GAMEPAD_BUTTON_SOUTH,false));
    pump();
    data=read_pad();
    assert(last_claim_deflection==0 && !last_claim_pressed);
    inject(path,"ry=255");
    data=read_pad();
    assert(last_claim_deflection==127 && !last_claim_pressed);
    /* Same-second Windows pad-file writes are distinguished by file size. */
    inject(path,"square\n");
    data=read_pad();
    assert(last_claim_deflection==0 && last_claim_pressed);
    inject(path,"");
    data=read_pad();
    const int calls=claim_calls;
    capture=1; /* the F1 menu holds the pad neutral: no evidence at all */
    data=read_pad();
    assert(claim_calls==calls);
    capture=0;
    data=read_pad();
    assert(data.right_x==200);
    capture=1;
    data=read_pad();
    assert(data.right_x==128 && data.buttons==0 && data.l2==0 && data.r2==0);
    mouse_axes[0]=128; mouse_buttons=0; capture=0;
    /* NM-5C: a menu pointer decision becomes exactly the controller's D-pad, Cross or Circle,
     * and is never controller evidence for Aim Assist. A released sample first ends the
     * after-capture hold that blanks held buttons. */
    /* Virtual triggers rest at the axis minimum (0 reads as half pressed: L2/R2 held). */
    assert(SDL_SetJoystickVirtualAxis(joystick,SDL_GAMEPAD_AXIS_LEFT_TRIGGER,-32768));
    assert(SDL_SetJoystickVirtualAxis(joystick,SDL_GAMEPAD_AXIS_RIGHT_TRIGGER,-32768));
    pump();
    data=read_pad();
    assert(!hold_after_capture && data.buttons==0);
    static const struct { uint32_t bits, buttons; } menu_cases[] = {
        {MENU_PAD_UP, BTN_UP}, {MENU_PAD_DOWN, BTN_DOWN}, {MENU_PAD_ACCEPT, BTN_CROSS}, {MENU_PAD_BACK, BTN_CIRCLE},
        {MENU_PAD_LEFT, BTN_LEFT}, {MENU_PAD_RIGHT, BTN_RIGHT}};
    for (size_t i=0;i<sizeof(menu_cases)/sizeof(*menu_cases);++i) {
        menu_bits=menu_cases[i].bits;
        data=read_pad();
        assert(data.buttons==menu_cases[i].buttons && data.l2==0 && data.r2==0);
        assert(!last_claim_pressed && last_claim_deflection==0);
    }
    menu_bits=0;
    data=read_pad();
    assert(data.buttons==0);
    SDL_CloseJoystick(joystick);
    if (gamepad) SDL_CloseGamepad(gamepad);
    gamepad=NULL;
    assert(SDL_DetachVirtualJoystick(id));
    SDL_Quit();
    unlink(path);
    puts("PASS: pad ABI, direct left/right clicks, unchanged shoulder input, SDL touch coordinates, overlay capture, native mouse ownership");
}
