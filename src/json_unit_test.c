#define _CRT_SECURE_NO_WARNINGS

#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>

#include "Json.h"
#include "JsonUtils.h"

#if defined(_MSC_VER) || defined(__MINGW32__) || defined(__cygwin__) || defined(_WIN32)
#include <Windows.h>

double _GetTime(void)
{
    LARGE_INTEGER t, f;
    QueryPerformanceCounter(&t);
    QueryPerformanceFrequency(&f);
    return (double)t.QuadPart / (double)f.QuadPart;
}

int64_t _GetFileSize(const char *filename) 
{
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (!GetFileAttributesExA(filename, GetFileExInfoStandard, &fad)) {
        return -1; // Error: call GetLastError() for details
    }
    LARGE_INTEGER size;
    size.HighPart = fad.nFileSizeHigh;
    size.LowPart = fad.nFileSizeLow;
    return (int64_t)size.QuadPart;
}
#elif defined(__unix__) || defined(__linux__) || defined(__APPLE__)
#include <unistd.h>
#include <sys/time.h>
#include <sys/stat.h>

double _GetTime(void)
{
    struct timespec t;
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t);
    return (double)t.tv_sec + (double)t.tv_nsec * 1e-9;
}

int64_t _GetFileSize(const char *filename) 
{
    struct stat st;
    if (stat(filename, &st) != 0) {
        return -1; // Error: check errno or use perror()
    }
    return (int64_t)st.st_size;
}
#endif

int main(int argc, char* argv[])
{
    if (argc < 2)
    {
        fprintf(stderr, "[cjson] usage: %s [files...]\n", argv[0]);
        return 1;
    }

    printf("[cjson] Start unit testing...\n");

    int   i, n;
    int   failed = 0;
    char* fileBuffer = NULL;
    int allocatorCapacity = 1024 * 1024; // 1MB temp buffer
    void* allocatorBuffer = malloc(allocatorCapacity);
    for (i = 1, n = argc; i < n; i++)
    {
        const char* filename = argv[i];
        printf("[cjson] Visit file: %s\n", filename);

        FILE* file = fopen(filename, "rb");
        if (file)
        {
            int fileSize;
            size_t bytesRead;

            fileSize = (int)_GetFileSize(filename);
            if (fileSize <= 0)
            {
                fprintf(stderr, "Cannot get size of file '%s'\n", filename);
                fclose(file);
                continue;
            }

            fileBuffer = (char*)realloc(fileBuffer, (fileSize + 1) * sizeof(char));
            if (!fileBuffer)
            {
                fclose(file);
                break;
            }

            // Read in binary mode: fileSize counts raw bytes (including CRLF),
            // while text-mode reads translate CRLF and return fewer bytes.
            bytesRead = fread(fileBuffer, 1, (size_t)fileSize, file);
            fclose(file);

            fileBuffer[bytesRead] = 0;

            double dt = _GetTime();
            Json value;
            const JsonResult result = JsonParse(fileBuffer, (int32_t)bytesRead, JsonParseFlags_Default, allocatorBuffer, allocatorCapacity, (Json*)&value);
            if (result.error != JsonError_None)
            {
                fprintf(stderr, "Parsing file '%s' error: %s\n", filename, result.message);
                failed = 1;
                continue;
            }
            dt = _GetTime() - dt;

            if (value.type == JsonType_Array)
            {
                const Json firstObject = value.length > 0 ? value.array[0] : JSON_NULL;

                //
                Json idValue;
                if (JsonFind(firstObject, "_id", (Json*)&idValue))
                {
                    printf("idValue: ");
                    JsonPrint(idValue, stdout);
                    printf("\n");
                }
            }

            printf(
                "Parsed file '%s'\n"
                "\t- file size:\t%dB\n"
                "\t- memory:\t%dB\n"
                "\t- times:\t%lfs\n\n", filename, fileSize, result.memoryUsage, dt);
        }
    }

    printf("[cjson] Unit testing succeed.\n");
    free(allocatorBuffer);
    free(fileBuffer);

    return failed ? 1 : 0;    
}

