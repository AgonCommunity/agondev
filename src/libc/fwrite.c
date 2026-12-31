/* fwrite
   ------

The C library function size_t fwrite(const void *ptr, size_t size, size_t nmemb, FILE *stream)
writes data from the array pointed to, by ptr to the given stream.

Declaration: Following is the declaration for fwrite() function.
  size_t fwrite(const void *ptr, size_t size, size_t nmemb, FILE *stream)

Parameters
  ptr −     This is the pointer to the array of elements to be written.
  size −    This is the size in bytes of each element to be written.
  nmemb −   This is the number of elements, each one with a size of size bytes.
  stream −  This is the pointer to a FILE object that specifies an output stream.

Return Value
    This function returns the total number of elements successfully returned as a size_t object,
    which is an integral data type. If this number differs from the nmemb parameter, it will
    show an error.
*/

#include <stdio.h>
#include <agon/mos.h>

size_t fwrite(const void *__restrict ptr, size_t size, size_t count, FILE *__restrict stream)
{
    if (!size || !count || !stream || stream == stdin) return 0;
    /* Byte transfers cannot overflow and need no element-count division. */
    size_t len = count;
    if (size != 1)
    {
        len = size * count;
        if (len / size != count)
        {
            stream->err = 1;
            return 0;
        }
    }

    /* Preserve the selected stream and translate LF exactly as fputc does. */
    size_t nbytes;
    if (stream->text_mode || stream->fhandle >= FH_STDIN)
    {
        const unsigned char *p = ptr;
        for (nbytes = 0; nbytes < len; ++nbytes)
            if (fputc(p[nbytes], stream) == EOF) break;
    }
    else
    {
        nbytes = mos_fwrite(stream->fhandle, (char *)ptr, len);
        if (nbytes != len) stream->err = 1;
    }
    return size == 1 ? nbytes : nbytes / size;
}
