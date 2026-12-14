/* The Android side of the plat_* calls: files in the app's internal storage, and CicadaActivity.java for alarms,
 * notifications, the widget and the soft keyboard. Everything runs on raylib's android_main thread. */
#include "app.h"
#include <android/native_activity.h>
#include <android/window.h>
#include <android_native_app_glue.h>
#include <jni.h>
#include <stdio.h>
#include <string.h>

struct android_app *GetAndroidApp(void);

/* raylib attaches and detaches this thread around its own JNI calls, so the env is looked up every time */
static JNIEnv *jni(void)
{
    JavaVM *vm = GetAndroidApp()->activity->vm;
    JNIEnv *env = NULL;
    if ((*vm)->GetEnv(vm, (void **)&env, JNI_VERSION_1_6) == JNI_OK) return env;
    if ((*vm)->AttachCurrentThread(vm, &env, NULL) != JNI_OK) return NULL;
    return env;
}

static jmethodID method(JNIEnv *e, const char *name, const char *sig)
{
    jobject act = GetAndroidApp()->activity->clazz;
    jclass c = (*e)->GetObjectClass(e, act);
    jmethodID m = (*e)->GetMethodID(e, c, name, sig);
    (*e)->DeleteLocalRef(e, c);
    if ((*e)->ExceptionCheck(e)) {
        (*e)->ExceptionDescribe(e);
        (*e)->ExceptionClear(e);
        return NULL;
    }
    return m;
}

static void clear(JNIEnv *e)
{
    if ((*e)->ExceptionCheck(e)) {
        (*e)->ExceptionDescribe(e);
        (*e)->ExceptionClear(e);
    }
}

const char *plat_data_dir(void) { return GetAndroidApp()->activity->internalDataPath; }

/* raylib asks for fullscreen; the status bar stays. The window is laid out edge to edge (CicadaActivity), so it keeps
 * the size raylib sized its surface to, and plat_safe_area keeps content clear of the bars. */
void plat_init(void)
{
    ANativeActivity_setWindowFlags(GetAndroidApp()->activity, 0, AWINDOW_FLAG_FULLSCREEN);
}

void plat_sync(void)
{
    char path[512];
    snprintf(path, sizeof path, "%s/alarms.txt", plat_data_dir());
    export_alarms(path);
    snprintf(path, sizeof path, "%s/widget.txt", plat_data_dir());
    export_widget(path);
    JNIEnv *e = jni();
    jmethodID m = e ? method(e, "sync", "()V") : NULL;
    if (!m) return;
    (*e)->CallVoidMethod(e, GetAndroidApp()->activity->clazz, m);
    clear(e);
}

/* AlarmManager posts the notifications, whether or not cicada is running */
void plat_notify(const char *title, const char *body)
{
    (void)title;
    (void)body;
}

void plat_dismiss(int id)
{
    JNIEnv *e = jni();
    jmethodID m = e ? method(e, "dismiss", "(I)V") : NULL;
    if (!m) return;
    (*e)->CallVoidMethod(e, GetAndroidApp()->activity->clazz, m, (jint)id);
    clear(e);
}

bool plat_ask_text(const char *title, const char *initial)
{
    JNIEnv *e = jni();
    jmethodID m = e ? method(e, "askText", "(Ljava/lang/String;Ljava/lang/String;)V") : NULL;
    if (!m) return false;
    jstring t = (*e)->NewStringUTF(e, title), i = (*e)->NewStringUTF(e, initial);
    (*e)->CallVoidMethod(e, GetAndroidApp()->activity->clazz, m, t, i);
    (*e)->DeleteLocalRef(e, t);
    (*e)->DeleteLocalRef(e, i);
    clear(e);
    return true;
}

void plat_ready(void)
{
    JNIEnv *e = jni();
    jmethodID m = e ? method(e, "ready", "()V") : NULL;
    if (!m) return;
    (*e)->CallVoidMethod(e, GetAndroidApp()->activity->clazz, m);
    clear(e);
}

void plat_end_text(void)
{
    JNIEnv *e = jni();
    jmethodID m = e ? method(e, "endText", "()V") : NULL;
    if (!m) return;
    (*e)->CallVoidMethod(e, GetAndroidApp()->activity->clazz, m);
    clear(e);
}

/* asked ten times a second: often enough to follow the keyboard sliding in */
float plat_keyboard(void)
{
    static float h;
    static double asked = -10;
    if (GetTime() - asked < 0.1) return h;
    asked = GetTime();
    JNIEnv *e = jni();
    jmethodID m = e ? method(e, "keyboard", "()I") : NULL;
    if (!m) return h = 0;
    h = (float)(*e)->CallIntMethod(e, GetAndroidApp()->activity->clazz, m);
    clear(e);
    return h;
}

bool plat_take_text(char *out, int n)
{
    JNIEnv *e = jni();
    jmethodID m = e ? method(e, "takeText", "()Ljava/lang/String;") : NULL;
    if (!m) return false;
    jstring s = (jstring)(*e)->CallObjectMethod(e, GetAndroidApp()->activity->clazz, m);
    clear(e);
    if (!s) return false;
    const char *c = (*e)->GetStringUTFChars(e, s, NULL);
    snprintf(out, n, "%s", c);
    (*e)->ReleaseStringUTFChars(e, s, c);
    (*e)->DeleteLocalRef(e, s);
    return true;
}

int plat_sounds(char *out, int n)
{
    out[0] = 0;
    JNIEnv *e = jni();
    jmethodID m = e ? method(e, "sounds", "()Ljava/lang/String;") : NULL;
    if (!m) return 0;
    jstring s = (jstring)(*e)->CallObjectMethod(e, GetAndroidApp()->activity->clazz, m);
    clear(e);
    if (!s) return 0;
    const char *c = (*e)->GetStringUTFChars(e, s, NULL);
    /* only whole lines: a cut one would keep a wrong URI */
    int len = (int)strlen(c);
    if (len >= n) {
        len = n - 1;
        while (len > 0 && c[len - 1] != '\n') len--;
    }
    memcpy(out, c, len);
    out[len] = 0;
    (*e)->ReleaseStringUTFChars(e, s, c);
    (*e)->DeleteLocalRef(e, s);
    int lines = 0;
    for (const char *p = out; *p; p++) lines += *p == '\n';
    return lines;
}

void plat_preview(const char *uri)
{
    JNIEnv *e = jni();
    jmethodID m = e ? method(e, "preview", "(Ljava/lang/String;)V") : NULL;
    if (!m) return;
    jstring u = uri ? (*e)->NewStringUTF(e, uri) : NULL;
    (*e)->CallVoidMethod(e, GetAndroidApp()->activity->clazz, m, u);
    if (u) (*e)->DeleteLocalRef(e, u);
    clear(e);
}

/* asked once a second: bars come and go with rotation and gesture settings */
Rectangle plat_safe_area(float w, float h)
{
    static float l, t, r, b;
    static double asked = -10;
    if (GetTime() - asked > 1) {
        asked = GetTime();
        JNIEnv *e = jni();
        jmethodID m = e ? method(e, "insets", "()Ljava/lang/String;") : NULL;
        jstring s = m ? (jstring)(*e)->CallObjectMethod(e, GetAndroidApp()->activity->clazz, m) : NULL;
        if (e) clear(e);
        if (s) {
            const char *c = (*e)->GetStringUTFChars(e, s, NULL);
            int il, it, ir, ib;
            if (sscanf(c, "%d %d %d %d", &il, &it, &ir, &ib) == 4) l = il, t = it, r = ir, b = ib;
            (*e)->ReleaseStringUTFChars(e, s, c);
            (*e)->DeleteLocalRef(e, s);
        }
    }
    return (Rectangle){l, t, w - l - r, h - t - b};
}

bool plat_touch(void) { return true; }

void plat_background(void)
{
    JNIEnv *e = jni();
    jmethodID m = e ? method(e, "moveTaskToBack", "(Z)Z") : NULL;
    if (!m) return;
    (*e)->CallBooleanMethod(e, GetAndroidApp()->activity->clazz, m, JNI_TRUE);
    clear(e);
}

int plat_take_launch(bool *new_reminder)
{
    *new_reminder = false;
    JNIEnv *e = jni();
    jmethodID m = e ? method(e, "takeLaunch", "()I") : NULL;
    if (!m) return -1;
    int v = (*e)->CallIntMethod(e, GetAndroidApp()->activity->clazz, m);
    clear(e);
    if (v < 0) return -1;
    *new_reminder = v & 0x100;
    return v & 0xff;
}

static void call_void(const char *name)
{
    JNIEnv *e = jni();
    jmethodID m = e ? method(e, name, "()V") : NULL;
    if (!m) return;
    (*e)->CallVoidMethod(e, GetAndroidApp()->activity->clazz, m);
    clear(e);
}

void plat_update_check(void) { call_void("updateCheck"); }

void plat_update_install(void) { call_void("updateInstall"); }

int plat_update_state(char *out, int n)
{
    out[0] = 0;
    JNIEnv *e = jni();
    jmethodID ms = e ? method(e, "updateState", "()I") : NULL;
    jmethodID mt = e ? method(e, "updateText", "()Ljava/lang/String;") : NULL;
    if (!ms || !mt) return UP_IDLE;
    jobject act = GetAndroidApp()->activity->clazz;
    int st = (*e)->CallIntMethod(e, act, ms);
    clear(e);
    jstring s = (jstring)(*e)->CallObjectMethod(e, act, mt);
    clear(e);
    if (s) {
        const char *c = (*e)->GetStringUTFChars(e, s, NULL);
        snprintf(out, n, "%s", c);
        (*e)->ReleaseStringUTFChars(e, s, c);
        (*e)->DeleteLocalRef(e, s);
    }
    return st;
}
