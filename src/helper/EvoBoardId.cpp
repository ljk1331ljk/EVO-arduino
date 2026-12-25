#include "EvoBoardId.h"
#include <Arduino.h>
#include <nvs.h>
#include <string.h>

static const char *const NVS_NAMESPACE = "evo_id";
static const char *const NVS_KEY = "board";
static const size_t MAX_LENGTH = 64;

bool EvoBoardId::read(EvoBoardId &id)
{
    char text[MAX_LENGTH + 1] = {};
    size_t length = MAX_LENGTH;
    nvs_handle_t nvs;
    if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &nvs) != ESP_OK)
        return false;
    const esp_err_t result = nvs_get_blob(nvs, NVS_KEY, text, &length);
    nvs_close(nvs);
    if (result != ESP_OK)
        return false;

    // Later versions may add fields after these three.
    char *fields[3] = {text, nullptr, nullptr};
    for (uint8_t i = 1; i < 3; ++i)
    {
        char *comma = strchr(fields[i - 1], ',');
        if (!comma)
            return false;
        *comma = '\0';
        fields[i] = comma + 1;
    }
    fields[2][strcspn(fields[2], ",")] = '\0';
    if (!*fields[0])
        return false;
    strlcpy(id.model, fields[0], sizeof(id.model));
    strlcpy(id.revision, fields[1], sizeof(id.revision));
    strlcpy(id.source, fields[2], sizeof(id.source));
    return true;
}

static void saveConfirmed(const char *model, const char *revision)
{
    char text[MAX_LENGTH + 1];
    const int length = snprintf(text, sizeof(text), "%s,%s,hw", model, revision);
    nvs_handle_t nvs;
    if (length < 0 || length > (int)MAX_LENGTH || nvs_open(NVS_NAMESPACE, NVS_READWRITE, &nvs) != ESP_OK)
        return;
    if (nvs_set_blob(nvs, NVS_KEY, text, length) == ESP_OK)
        nvs_commit(nvs);
    nvs_close(nvs);
}

void EvoBoardId::check(const char *model, bool confirmed)
{
    EvoBoardId saved;
    const bool found = read(saved);
    const bool same = found && strcmp(saved.model, model) == 0;
    const bool fromBuild = found && strcmp(saved.source, "build") == 0;
    const bool fromHardware = found && strcmp(saved.source, "hw") == 0;

    // Any other source, also one from a later version, counts as set by hand and stays.
    if (confirmed && (!found || fromBuild || (fromHardware && !same)))
        saveConfirmed(model, same ? saved.revision : "");
    if (found && !same)
        Serial.printf("Warning: this board is saved as %s, but the program was made for %s. Check the board choice.\n",
                      saved.model, model);
}
