#include "replace_open.h"

#include "platform_io.h"

#include <cerrno>
#include <fcntl.h>

// The step both opens share, after one failed with errno `error`: removes path
// when the open was refused (EACCES, EPERM) and path is a regular file. True
// when it was removed and the open is worth trying again.
static bool removeUnwritableFile(const char* path, int error)
{
	if (error != EACCES && error != EPERM)
		return false;

	struct _stat st;
	if (_stat(path, &st) != 0 || (st.st_mode & S_IFMT) != S_IFREG)
		return false;

#ifdef PLATFORM_WINDOWS
	// remove() refuses a read-only file here
	_chmod(path, _S_IREAD | _S_IWRITE);
#endif
	if (remove(path) != 0)
		return false;

	fprintf(stderr, "replaced a file that could not be overwritten: %s\n", path);
	return true;
}

FILE* fopenReplacing(const char* path, const char* mode)
{
	FILE* f = fopen(path, mode);
	if (f || mode[0] != 'w')
		return f;

	const int error = errno;
	if (removeUnwritableFile(path, error))
		return fopen(path, mode);
	errno = error;
	return NULL;
}

int openReplacing(const char* path, int flags, int permissions)
{
	int fd = _open(path, flags, permissions);
	if (fd >= 0 || !(flags & _O_TRUNC))
		return fd;

	const int error = errno;
	if (removeUnwritableFile(path, error))
		return _open(path, flags, permissions);
	errno = error;
	return -1;
}
