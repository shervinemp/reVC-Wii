#ifndef WII_AUDIO_TEST_MPG123_H
#define WII_AUDIO_TEST_MPG123_H

/* Minimal libmpg123 surface for the WiiAudioDecoder host test section.  The
 * decoder test only exercises WAV decoding (including malformed chunks); the
 * MPEG functions are stubs and are never expected to decode a stream. */

#include <stddef.h>
#include <sys/types.h>

typedef struct mpg123_handle_struct mpg123_handle;
typedef long mpg123_ssize_t;

#define MPG123_OK 0
#define MPG123_ERR -1
#define MPG123_DONE -12

#define MPG123_ADD_FLAGS 1
#define MPG123_GAPLESS 0x0001
#define MPG123_FUZZY 0x0002
#define MPG123_SKIP_ID3V2 0x0004

#define MPG123_MONO 0x1
#define MPG123_STEREO 0x2
#define MPG123_ENC_SIGNED_16 0x200

#ifdef __cplusplus
extern "C" {
#endif

int mpg123_init(void);
void mpg123_exit(void);
mpg123_handle *mpg123_new(const char *decoder, int *error);
void mpg123_delete(mpg123_handle *handle);
const char *mpg123_strerror(mpg123_handle *handle);
int mpg123_param(mpg123_handle *handle, int type, long value, double fvalue);
int mpg123_format_none(mpg123_handle *handle);
void mpg123_rates(const long **list, size_t *number);
int mpg123_format(mpg123_handle *handle, long rate, int channels, int encodings);
int mpg123_replace_reader_handle(mpg123_handle *handle,
                                 mpg123_ssize_t (*read)(void *, void *, size_t),
                                 off_t (*lseek)(void *, off_t, int),
                                 void (*cleanup)(void *));
int mpg123_open_handle(mpg123_handle *handle, void *io);
int mpg123_getformat(mpg123_handle *handle, long *rate, int *channels,
                     int *encoding);
int mpg123_read(mpg123_handle *handle, unsigned char *out, size_t size,
                size_t *done);
off_t mpg123_seek(mpg123_handle *handle, off_t sampleoff, int whence);
off_t mpg123_tell(mpg123_handle *handle);
off_t mpg123_length(mpg123_handle *handle);
int mpg123_close(mpg123_handle *handle);

#ifdef __cplusplus
}
#endif

#endif
