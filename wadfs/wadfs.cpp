#define FUSE_USE_VERSION 26
#define _FILE_OFFSET_BITS 64
// doc specifies this version and offset for FUSE
#include <fuse.h>
#include <string>
#include <vector>
#include <errno.h>
#include <cstring>
#include "../libWad/Wad.h"
// Include FUSE library, errno is for some common files systems errors, and include library from parent dir
using namespace std;

// global pointer to the loaded WAD, can use FUSE funcs on this
static Wad* globalWad = nullptr;
// get file or directory attributes
static int wad_getattr(const char *path, struct stat *statBuffer) {
    // fill out stat buffer with zeroes
    memset(statBuffer, 0, sizeof(struct stat));
    string sPath(path);
    if (globalWad->isDirectory(sPath)) {
        // directory with full permissions
        statBuffer->st_mode = S_IFDIR | 0777;
        statBuffer->st_nlink = 2;
        return 0;
    }
    if (globalWad->isContent(sPath)) {
        // file with full permissions, set size
        statBuffer->st_mode = S_IFREG | 0777;
        statBuffer->st_nlink = 1;
        statBuffer->st_size = globalWad->getSize(sPath);
        return 0;
    }
    // error if there is no such entity for getattr
    return -ENOENT;
}
// create a file node
static int wad_mknod(const char *path, mode_t mode, dev_t rdev) {
    // Only create normal file, S_ISREG checks for this
    if (S_ISREG(mode)) {
        globalWad->createFile(string(path));
        return 0;
    }
    // If you shouldn't be able to create
    return -EPERM;
}
// create a directory
static int wad_mkdir(const char *path, mode_t mode) {
    globalWad->createDirectory(string(path));
    return 0;
}
// read data from file
static int wad_read(const char *path, char *buff, size_t size, off_t offset, struct fuse_file_info *fileInfo) {
    // get contents
    int numRead = globalWad->getContents(string(path), buff, (int)size, (int)offset);
    if (numRead < 0) {
        // If there isnt the entity
        return -ENOENT;
    }
    return numRead;
}
// write data to file
static int wad_write(const char *path, const char *buff, size_t size, off_t offset, struct fuse_file_info *fileInfo) {
    // call lib to write
    int numWritten = globalWad->writeToFile(string(path), buff, (int)size, (int)offset);
    if (numWritten < 0) {
        // If can't write
        return -EPERM;
    }
    return numWritten;
}
// read entries in a directory. parameter filler is used to add entries to buffer
static int wad_readdir(const char *path, void* buff, fuse_fill_dir_t filler, off_t offset, struct fuse_file_info *fileInfo) {
    // directories have . for self and .. for parent
    filler(buff, ".", NULL, 0);
    filler(buff, "..", NULL, 0);
    vector<string> entries;
    if (globalWad->getDirectory(string(path), &entries) >= 0) {
        // add in children from library
        for (const string& entry : entries) {
            filler(buff, entry.c_str(), NULL, 0);
        }
    }
    else {
        return -ENOENT;
    }
    return 0;
}
// Here I map my own functions to the FUSE structure
static struct fuse_operations wad_ops = {
    .getattr = wad_getattr,
    .mknod = wad_mknod,
    .mkdir = wad_mkdir,
    .read = wad_read,
    .write = wad_write,
    .readdir = wad_readdir,
};

// main func for FUSE daemon
int main(int argc, char *argv[]) {
    // need atleast three args
    if (argc < 3) {
        return 1;
    }
    // Wad file is second to last
    string wadPath = argv[argc-2];
    // load wad file before FUSE
    globalWad = Wad::loadWad(wadPath);
    if (globalWad == nullptr || globalWad->getMagic().empty()) {
        return 1;
    }
    // can remove WAD file path from argv so FUSE doesn't go over it
    argv[argc - 2] = argv[argc - 1];
    argv[argc - 1] = NULL;
    argc--;

    // control goes to fuse
    return fuse_main(argc, argv, &wad_ops, NULL);
}