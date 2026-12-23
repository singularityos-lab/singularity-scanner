#define _GNU_SOURCE
#include <foundation/runtime.h>
#include <pthread.h>
#include <sane/sane.h>
#include <sane/saneopts.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    SANE_Handle handle;
    char *error;
} sinty_sane;

static pthread_mutex_t bridge_lock = PTHREAD_MUTEX_INITIALIZER;
static _Atomic(sinty_sane *) current;
static char *current_name;
static int initialized;
static atomic_int cancelled;
static SANE_Parameters parameters;
static uint8_t chunk[65536];

static char *native_text(const fdn_string *value)
{
    return strndup(value->data ? value->data : "", value->length);
}

static void copy_result(fdn_string *result, const char *value)
{
    fdn_string source = fdn_string_static(value, strlen(value));
    *result = foundation_runtime_string_copy(&source);
}

static void append(char **out, const char *value, const char *separator)
{
    char *grown = NULL;
    if (asprintf(&grown, "%s%s%s", *out ? *out : "", value ? value : "", separator) < 0)
        return;
    free(*out);
    *out = grown;
}

static void take_result(fdn_string *result, char *value)
{
    copy_result(result, value ? value : "");
    free(value);
}

void sinty_scanner_lock(void)
{
    pthread_mutex_lock(&bridge_lock);
}

void sinty_scanner_unlock(void)
{
    pthread_mutex_unlock(&bridge_lock);
}

void sinty_scanner_init(void)
{
    SANE_Int version = 0;
    if (!initialized)
        initialized = sane_init(&version, NULL) == SANE_STATUS_GOOD;
}

void sinty_scanner_devices(fdn_string *result)
{
    const SANE_Device **list = NULL;
    char *out = NULL;
    if (sane_get_devices(&list, SANE_FALSE) == SANE_STATUS_GOOD && list) {
        for (int i = 0; list[i]; i++) {
            append(&out, list[i]->name, "\t");
            append(&out, list[i]->vendor, "\t");
            append(&out, list[i]->model, "\t");
            append(&out, list[i]->type, "\n");
        }
    }
    take_result(result, out);
}

void sinty_scanner_close(void)
{
    sinty_sane *sane = atomic_exchange(&current, NULL);
    free(current_name);
    current_name = NULL;
    if (!sane)
        return;
    sane_close(sane->handle);
    free(sane->error);
    free(sane);
}

int32_t sinty_scanner_open(const fdn_string *name, fdn_string *error)
{
    char *device = native_text(name);
    if (atomic_load(&current) && current_name && strcmp(current_name, device) == 0) {
        free(device);
        return 1;
    }
    sinty_scanner_close();
    SANE_Handle handle = NULL;
    SANE_Status status = sane_open(device, &handle);
    if (status != SANE_STATUS_GOOD) {
        copy_result(error, sane_strstatus(status));
        free(device);
        return 0;
    }
    sinty_sane *sane = calloc(1, sizeof(sinty_sane));
    sane->handle = handle;
    current_name = device;
    atomic_store(&current, sane);
    return 1;
}

static int find_option(sinty_sane *sane, const char *option, const SANE_Option_Descriptor **out)
{
    if (!sane)
        return -1;
    for (SANE_Int i = 1;; i++) {
        const SANE_Option_Descriptor *d = sane_get_option_descriptor(sane->handle, i);
        if (!d)
            return -1;
        if (d->name && strcmp(d->name, option) == 0 && SANE_OPTION_IS_ACTIVE(d->cap)) {
            *out = d;
            return i;
        }
    }
}

void sinty_scanner_choices(const fdn_string *option, fdn_string *result)
{
    char *name = native_text(option);
    const SANE_Option_Descriptor *d = NULL;
    char *out = NULL;
    if (find_option(atomic_load(&current), name, &d) >= 0 && d->type == SANE_TYPE_STRING &&
        d->constraint_type == SANE_CONSTRAINT_STRING_LIST) {
        for (int i = 0; d->constraint.string_list[i]; i++)
            append(&out, d->constraint.string_list[i], "\n");
    }
    free(name);
    take_result(result, out);
}

static double word_value(const SANE_Option_Descriptor *d, SANE_Word w)
{
    return d->type == SANE_TYPE_FIXED ? SANE_UNFIX(w) : (double)w;
}

static void append_number(char **out, int value)
{
    char digits[16];
    snprintf(digits, sizeof digits, "%d", value);
    append(out, digits, "\n");
}

void sinty_scanner_resolutions(fdn_string *result)
{
    static const int common[] = { 75, 100, 150, 200, 300, 400, 600, 1200 };
    const SANE_Option_Descriptor *d = NULL;
    char *out = NULL;
    if (find_option(atomic_load(&current), SANE_NAME_SCAN_RESOLUTION, &d) >= 0) {
        if (d->constraint_type == SANE_CONSTRAINT_WORD_LIST) {
            for (int i = 1; i <= d->constraint.word_list[0]; i++)
                append_number(&out, (int)word_value(d, d->constraint.word_list[i]));
        } else if (d->constraint_type == SANE_CONSTRAINT_RANGE) {
            double lo = word_value(d, d->constraint.range->min);
            double hi = word_value(d, d->constraint.range->max);
            for (size_t i = 0; i < sizeof common / sizeof common[0]; i++)
                if (common[i] >= lo && common[i] <= hi)
                    append_number(&out, common[i]);
        }
    }
    take_result(result, out);
}

int32_t sinty_scanner_set_string(const fdn_string *option, const fdn_string *value)
{
    char *name = native_text(option);
    char *chosen = native_text(value);
    const SANE_Option_Descriptor *d = NULL;
    sinty_sane *sane = atomic_load(&current);
    int n = find_option(sane, name, &d);
    int done = 0;
    if (n >= 0 && d->type == SANE_TYPE_STRING && SANE_OPTION_IS_SETTABLE(d->cap) && d->size > 0) {
        size_t length = strlen(chosen);
        size_t size = (size_t)d->size;
        char *buffer = calloc(1, (size > length + 1 ? size : length + 1));
        memcpy(buffer, chosen, length < size ? length : size - 1);
        done = sane_control_option(sane->handle, n, SANE_ACTION_SET_VALUE, buffer, NULL) == SANE_STATUS_GOOD;
        free(buffer);
    }
    free(chosen);
    free(name);
    return done;
}

static SANE_Word constrained(const SANE_Option_Descriptor *d, SANE_Word w)
{
    if (d->constraint_type == SANE_CONSTRAINT_RANGE) {
        if (w < d->constraint.range->min)
            return d->constraint.range->min;
        return w > d->constraint.range->max ? d->constraint.range->max : w;
    }
    if (d->constraint_type == SANE_CONSTRAINT_WORD_LIST) {
        SANE_Word best = d->constraint.word_list[1];
        for (int i = 1; i <= d->constraint.word_list[0]; i++)
            if (abs(d->constraint.word_list[i] - w) < abs(best - w))
                best = d->constraint.word_list[i];
        return best;
    }
    return w;
}

int32_t sinty_scanner_set_number(const fdn_string *option, double value)
{
    char *name = native_text(option);
    const SANE_Option_Descriptor *d = NULL;
    sinty_sane *sane = atomic_load(&current);
    int n = find_option(sane, name, &d);
    free(name);
    if (n < 0 || !SANE_OPTION_IS_SETTABLE(d->cap))
        return 0;
    if (d->type != SANE_TYPE_FIXED && d->type != SANE_TYPE_INT)
        return 0;
    SANE_Word w = constrained(d, d->type == SANE_TYPE_FIXED ? SANE_FIX(value) : (SANE_Word)(value + 0.5));
    if (d->size > (SANE_Int)sizeof(SANE_Word)) {
        size_t count = (size_t)d->size / sizeof(SANE_Word);
        SANE_Word *values = calloc(count, sizeof(SANE_Word));
        for (size_t i = 0; i < count; i++)
            values[i] = w;
        SANE_Status status = sane_control_option(sane->handle, n, SANE_ACTION_SET_VALUE, values, NULL);
        free(values);
        return status == SANE_STATUS_GOOD;
    }
    return sane_control_option(sane->handle, n, SANE_ACTION_SET_VALUE, &w, NULL) == SANE_STATUS_GOOD;
}

double sinty_scanner_max_number(const fdn_string *option)
{
    char *name = native_text(option);
    const SANE_Option_Descriptor *d = NULL;
    int n = find_option(atomic_load(&current), name, &d);
    free(name);
    if (n < 0)
        return -1;
    if (d->constraint_type == SANE_CONSTRAINT_RANGE)
        return word_value(d, d->constraint.range->max);
    double best = -1;
    if (d->constraint_type == SANE_CONSTRAINT_WORD_LIST) {
        for (int i = 1; i <= d->constraint.word_list[0]; i++) {
            double candidate = word_value(d, d->constraint.word_list[i]);
            if (candidate > best)
                best = candidate;
        }
    }
    return best;
}

int32_t sinty_scanner_start(fdn_string *error)
{
    sinty_sane *sane = atomic_load(&current);
    SANE_Status status = sane_start(sane->handle);
    if (status == SANE_STATUS_NO_DOCS)
        return 2;
    if (status != SANE_STATUS_GOOD) {
        copy_result(error, sane_strstatus(status));
        return 0;
    }
    status = sane_get_parameters(sane->handle, &parameters);
    if (status != SANE_STATUS_GOOD) {
        copy_result(error, sane_strstatus(status));
        sane_cancel(sane->handle);
        return 0;
    }
    return 1;
}

int32_t sinty_scanner_parameter(int32_t which)
{
    switch (which) {
    case 0:
        return parameters.format;
    case 1:
        return parameters.last_frame ? 1 : 0;
    case 2:
        return parameters.bytes_per_line;
    case 3:
        return parameters.pixels_per_line;
    case 4:
        return parameters.lines;
    default:
        return parameters.depth;
    }
}

int32_t sinty_scanner_read(void)
{
    sinty_sane *sane = atomic_load(&current);
    SANE_Int length = 0;
    SANE_Status status = sane_read(sane->handle, chunk, sizeof chunk, &length);
    if (status == SANE_STATUS_GOOD)
        return length;
    if (status == SANE_STATUS_EOF)
        return -2;
    if (status == SANE_STATUS_CANCELLED)
        return -3;
    free(sane->error);
    sane->error = strdup(sane_strstatus(status));
    return -1;
}

const uint8_t *sinty_scanner_chunk(void)
{
    return chunk;
}

void sinty_scanner_last_error(fdn_string *result)
{
    sinty_sane *sane = atomic_load(&current);
    copy_result(result, sane && sane->error ? sane->error : "");
}

void sinty_scanner_cancel(void)
{
    sinty_sane *sane = atomic_load(&current);
    if (sane)
        sane_cancel(sane->handle);
}

void sinty_scanner_set_cancelled(int32_t value)
{
    atomic_store(&cancelled, value);
}

int32_t sinty_scanner_cancelled(void)
{
    return atomic_load(&cancelled);
}
