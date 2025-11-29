#include "mime.h"

#include <ctype.h>
#include <string.h>

static int strcasecmp_local(const char *s1, const char *s2)
{
    size_t i = 0;
    while (s1[i] != '\0' && s2[i] != '\0')
    {
        if (tolower((unsigned char)s1[i]) != tolower((unsigned char)s2[i]))
            return (int)(unsigned char)s1[i] - (int)(unsigned char)s2[i];
        i++;
    }
    return (int)(unsigned char)s1[i] - (int)(unsigned char)s2[i];
}

struct mime_entry
{
    const char *extension;
    const char *mime_type;
};

static const struct mime_entry mime_table[] = {
    { ".html", "text/html" },
    { ".htm", "text/html" },
    { ".css", "text/css" },
    { ".js", "application/javascript" },
    { ".json", "application/json" },
    { ".xml", "application/xml" },
    { ".txt", "text/plain" },
    { ".pdf", "application/pdf" },
    { ".jpg", "image/jpeg" },
    { ".jpeg", "image/jpeg" },
    { ".png", "image/png" },
    { ".gif", "image/gif" },
    { ".svg", "image/svg+xml" },
    { ".ico", "image/x-icon" },
    { ".webp", "image/webp" },
    { ".mp4", "video/mp4" },
    { ".mp3", "audio/mpeg" },
    { ".zip", "application/zip" },
    { ".tar", "application/x-tar" },
    { ".gz", "application/gzip" },
    { NULL, "application/octet-stream" } // Default fallback
};

const char *get_mime_type(const char *filepath)
{
    if (!filepath)
        return "application/octet-stream";

    // Find the last dot in the filename
    const char *dot = strrchr(filepath, '.');
    if (!dot)
        return "application/octet-stream";

    // Find the last slash to handle paths correctly
    const char *slash = strrchr(filepath, '/');
    if (slash && dot < slash)
        return "application/octet-stream";

    // Search in mime table
    for (size_t i = 0; mime_table[i].extension != NULL; i++)
    {
        if (strcasecmp_local(dot, mime_table[i].extension) == 0)
            return mime_table[i].mime_type;
    }

    // Default fallback
    return "application/octet-stream";
}

