/* LFS (*64) aliases */
open64 = open;
fopen64 = fopen;
stat64 = stat;
fstat64 = fstat;
lseek64 = lseek;
mmap64 = mmap;
fstatat64 = fstatat;
ftello64 = ftello;
fseeko64 = fseeko;
fcntl64 = fcntl;
ftell64 = ftell;
fseek64 = fseek;
creat64 = creat;
readdir64 = readdir;
lstat64 = lstat;
fallocate64 = fallocate;
setrlimit64 = setrlimit;
freopen64 = freopen;
mkostemp64 = mkostemp;
nftw64 = nftw;

PROVIDE(posix_spawn_file_actions_addclosefrom_np)

/* miniz / zlib aliases */
deflate = mz_deflate;
inflate = mz_inflate;
deflateInit = mz_deflateInit;
inflateInit = mz_inflateInit;
deflateEnd = mz_deflateEnd;
inflateEnd = mz_inflateEnd;
compressBound = mz_compressBound;
compress2 = mz_compress2;
inflateInit2 = mz_inflateInit2;
deflateInit2 = mz_deflateInit2;
deflateInit_ = mz_deflateInit;
deflateInit2_ = mz_deflateInit2;
inflateInit_ = mz_inflateInit;
inflateInit2_ = mz_inflateInit2;
