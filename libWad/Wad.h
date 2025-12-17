#ifndef WAD_H
#define WAD_H

#include <string>
#include <vector>
#include <stdint.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <cstring>
#include <cctype>
// Imports for standard C library stuff, POSIX, uint, memset, and isdigit()

using namespace std;

// Wad nodes for the filesystem tree. Variables for things like name, if it is a directory
// offset, length, parent node, children nodes, and descriptor index
struct WadNode {
    string name;
    bool isDirectory;
    uint32_t wadOffset;
    uint32_t wadLength;
    WadNode* parent;
    vector<WadNode*> children;
    int descriptorIndex;
    // directory
    WadNode(string name, bool isDirect, WadNode* prnt) :
        name(name), isDirectory(isDirect), wadOffset(0), wadLength(0), parent(prnt), descriptorIndex(-1) {}
    // Files
    WadNode(string name, uint32_t offset, uint32_t length, WadNode* prnt, int descIndex) :
        name(name), isDirectory(false), wadOffset(offset), wadLength(length), parent(prnt), descriptorIndex(descIndex) {}
};

// Header for Wad files
struct WadHeader {
    char magic[4];
    uint32_t numDescriptors;
    uint32_t descriptorOffset;
};
// Descriptor for Wad files
struct WadDescriptor {
    uint32_t wadOffset;
    uint32_t wadLength;
    char name[8];
};


class Wad {
public:
    // required functions
    static Wad* loadWad(const string &path);
    string getMagic();
    bool isContent(const string &path);
    bool isDirectory(const string &path);
    int getSize(const string &path);
    int getContents(const string &path, char *buffer, int length, int offset = 0);
    int getDirectory(const string &path, vector<string> *directory);
    void createDirectory(const string &path);
    void createFile(const string &path);
    int writeToFile(const string &path, const char *buffer, int length, int offset = 0);
    ~Wad();

private:
    // Constructor, variables, root node
    Wad(const string &path);
    int wadFd;
    string wadPath;
    WadHeader wadHeader;
    WadNode* rootNode;
    // Helper funcs
    WadNode* getNode(const string &path);
    void buildTree(vector<WadDescriptor>& descriptors, int &descIndex, WadNode* parent);
    int getParentEndIndex(WadNode* parent);
    int shiftData(uint32_t dataOffset, int shift);
    void deleteTree(WadNode* Node);
    void updateDescriptorIndices(WadNode* node, int startIndex, int shift);
};

#endif