#include <astrozip.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#endif

static int run(int argc, char **argv) {
    char error[1024];
    astrozip_options options;
    astrozip_status status;
    astrozip_options_init(&options);
    options.threads = 2;
    if (argc == 4 && strcmp(argv[1], "compress") == 0)
        status = astrozip_compress_file(argv[2], argv[3], &options, error, sizeof(error));
    else if (argc == 4 && strcmp(argv[1], "decompress") == 0)
        status = astrozip_decompress_file(argv[2], argv[3], &options, error, sizeof(error));
    else if ((argc == 3 || argc == 4) && strcmp(argv[1], "verify") == 0)
        status = astrozip_verify_file(argv[2], argc == 4 ? argv[3] : NULL, &options, error, sizeof(error));
    else if (argc == 3 && strcmp(argv[1], "info") == 0) {
        astrozip_archive_info info = {0};
        info.struct_size = sizeof(info);
        status = astrozip_get_archive_info(argv[2], &info, error, sizeof(error));
        if (status == ASTROZIP_OK)
            printf("AZ %u.%u; original=%" PRIu64 "; archive=%" PRIu64 "\n",
                info.archive_major, info.archive_minor, info.original_size, info.archive_size);
    } else {
        fprintf(stderr, "Usage: sdk_example compress|decompress INPUT OUTPUT\n"
            "       sdk_example verify ARCHIVE [ORIGINAL]\n       sdk_example info ARCHIVE\n");
        return 1;
    }
    if (status != ASTROZIP_OK) fprintf(stderr, "SDK error %d: %s\n", (int)status, error);
    return status == ASTROZIP_OK ? 0 : 1;
}
#ifdef _WIN32
int wmain(int argc, wchar_t **wide) {
    char **utf8 = (char **)calloc((size_t)argc, sizeof(char *));
    int i, result = 1;
    if (!utf8) return 1;
    for (i = 0; i < argc; ++i) {
        int size = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide[i], -1, NULL, 0, NULL, NULL);
        if (!size || !(utf8[i] = (char *)malloc((size_t)size))) goto cleanup;
        if (!WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide[i], -1, utf8[i], size, NULL, NULL)) goto cleanup;
    }
    result = run(argc, utf8);
cleanup:
    for (i = 0; i < argc; ++i) free(utf8[i]);
    free(utf8);
    return result;
}
#else
int main(int argc, char **argv) { return run(argc, argv); }
#endif
