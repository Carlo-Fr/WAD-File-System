#include "Wad.h"

// for loadWad, dynamically allocates and loads the new object
Wad* Wad::loadWad(const string &path) {
    return new Wad(path);
}

// Constructor: opens file, reads header and descriptorssm and builds tree
Wad::Wad(const string &path) {
    this->wadPath = path;
    this->wadFd = open(path.c_str(), O_RDWR);
    if (this->wadFd < 0) {
        return;
    }
    // Read the header
    ssize_t bytesRead = pread(this->wadFd, &this->wadHeader, sizeof(WadHeader), 0);
    if (bytesRead != sizeof(WadHeader)) {
        close(this->wadFd);
        return;
    }
    // Read descriptors
    uint32_t numDescriptors = this->wadHeader.numDescriptors;
    uint32_t descriptorOffset = this->wadHeader.descriptorOffset;
    vector<WadDescriptor> descriptors(numDescriptors);
    bytesRead = pread(this->wadFd, descriptors.data(), sizeof(WadDescriptor)*numDescriptors, descriptorOffset);
    if (bytesRead != sizeof(WadDescriptor)*numDescriptors) {
        close(this->wadFd);
        return;
    }
    // build tree
    this->rootNode = new WadNode("/", true, nullptr);
    int currIndex = 0;
    buildTree(descriptors, currIndex, this->rootNode);
}
// Destructor, uses my helper func and closes file
Wad::~Wad() {
    deleteTree(this->rootNode);
    close(this->wadFd);
}
// helper func to delete the tree and free memory, does so recursively
void Wad::deleteTree(WadNode* node) {
    if (node == nullptr) {
        return;
    }
    for (WadNode* child : node->children) {
        deleteTree(child);
    }
    delete node;
}
// helper function that recursivley goes through tree and updates indices by shift
void Wad::updateDescriptorIndices(WadNode* node, int startIndex, int shift) {
    if (node == nullptr) {
        return;
    }
    
    // If this node is at or after one inserted, shift its index
    if (node->descriptorIndex >= startIndex) {
        node->descriptorIndex += shift;
    }
    
    // Do recrusively for all children
    for (WadNode* child : node->children) {
        updateDescriptorIndices(child, startIndex, shift);
    }
}
// build tree, does so recursively by going through the descriptor list
// Moves through descriptor list with current passed in descriptor index to go through all descriptors
void Wad::buildTree(vector<WadDescriptor>& descriptors, int &descIndex, WadNode* parent) {
    while (descIndex < (int)this->wadHeader.numDescriptors) {
        WadDescriptor& desc = descriptors[descIndex];
        // Convert to proper stirng with null termination
        string nameString(desc.name, 8);
        size_t nullPosition = nameString.find('\0');
        if (nullPosition != string::npos) {
            nameString = nameString.substr(0, nullPosition);
        }
        // Check for End marker, if found can end the recursion
        if (nameString.find("_END") != string::npos && nameString.length() >= 5) {
            return;
        }
        // Check for Start marker
        if (nameString.find("_START") != string::npos && nameString.length() >= 7) {
            string dirName = nameString.substr(0, nameString.find("_START"));
            WadNode* dirNode = new WadNode(dirName, true, parent);
            dirNode->descriptorIndex = descIndex;
            parent->children.push_back(dirNode);
            descIndex++;
            // build tree from this directory
            buildTree(descriptors, descIndex, dirNode);
        }
        // Check for Map marker with format E#M#
        else if (nameString.length() == 4 && nameString[0] == 'E' && isdigit(nameString[1]) && nameString[2] == 'M' && isdigit(nameString[3])) {
            WadNode* mapNode = new WadNode(nameString, true, parent);
            mapNode->descriptorIndex = descIndex;
            parent->children.push_back(mapNode);
            descIndex++;
            // Map marker is followed by 10 files, so iterate through
            for (int i = 0; i < 10 && (descIndex + i) < (int)this->wadHeader.numDescriptors; ++i) {
                WadDescriptor& mapDesc = descriptors[descIndex + i];
                string childName(mapDesc.name, 8);
                size_t mapNullPosition = childName.find('\0');
                if (mapNullPosition != string::npos) {
                    childName = childName.substr(0, mapNullPosition);
                }
                WadNode* fileNode = new WadNode(childName, mapDesc.wadOffset, mapDesc.wadLength, mapNode, descIndex + i);
                mapNode->children.push_back(fileNode);
            }
            descIndex += 9;
        }
        // If its just a regular content file
        else {
            WadNode* fileNode = new WadNode(nameString, desc.wadOffset, desc.wadLength, parent, descIndex);
            parent->children.push_back(fileNode);
        }
        descIndex++;
    }
}

// helper for path to get node. returns pointer to WadNode if found through traversal
WadNode* Wad::getNode(const string &path) {
    if (path == "/") {
        return this->rootNode;
    }
    if (path.empty()) {
        return nullptr;
    }
    WadNode* curr = this->rootNode;
    string remainingPath = path;
    // get rid of leading slash
    if (remainingPath.length() > 0 && remainingPath[0] == '/') {
        remainingPath = remainingPath.substr(1);
    }
    // While loop goes through and splits path by '/'
    size_t start = 0;
    size_t end = remainingPath.find('/');
    while (end != string::npos) {
        string token = remainingPath.substr(start, end - start);
        if (!token.empty()) {
            WadNode* tokenChild = nullptr;
            for (WadNode* child : curr->children) {
                if (child->name == token) {
                    tokenChild = child;
                    break;
                }
            }
            if (tokenChild == nullptr) {
                return nullptr;
            }
            curr = tokenChild;
        }
        start = end + 1;
        end = remainingPath.find('/', start);
    }
    // last part of path
    string lastToken = remainingPath.substr(start);
    if (lastToken.empty()) {
        return curr;
    }
    // Locates last child
    for (WadNode* child : curr->children) {
        if (child->name == lastToken) {
            return child;
        }
    }
    return nullptr;
}

// start of some of the read stuff

// getter for the 4 byte magic string
string Wad::getMagic() {
    string magicString(this->wadHeader.magic, 4);
    return magicString;
}
// bool function for isContent, basically checks if path points to a file
bool Wad::isContent(const string &path) {
    WadNode* node = getNode(path);
    if (node == nullptr || node->isDirectory) {
        return false;
    }
    return true;
}
// bool func for isDirectory, checks if path points to directory
bool Wad::isDirectory(const string &path) {
    WadNode* node = getNode(path);
    if (node == nullptr || !node->isDirectory) {
        return false;
    }
    return true;
}
// func to get size of a file in bytes
int Wad::getSize(const string &path) {
    WadNode* node = getNode(path);
    if (node == nullptr || node->isDirectory) {
        return -1;
    }
    return (int)node->wadLength; 
}
// func to get contents from path
// Read lump data into buffer and uses parameters
int Wad::getContents(const string &path, char *buffer, int length, int offset) {
    WadNode* node = getNode(path);
    if (node == nullptr || node->isDirectory) {
        return -1;
    }
    // Shouldn't read past end of file
    int bytesRead = length;
    if (offset + length > (int)node->wadLength) {
        bytesRead = (int)node->wadLength - offset;
    }
    // problem if offset is past end or length negative
    if (bytesRead <= 0 || offset >= (int)node->wadLength) {
        return 0;
    }
    ssize_t numRead = pread(this->wadFd, buffer, bytesRead, node->wadOffset + offset);
    return (int)numRead;
}
// func to get a list of children from a directory, returns number of entries
int Wad::getDirectory(const string &path, vector<string> *directory) {
    WadNode* node = getNode(path);
    if (node == nullptr || !node->isDirectory) {
        return -1;
    }
    directory->clear();
    for (WadNode* child : node->children) {
        directory->push_back(child->name);
    }
    return (int)directory->size();
}

// Here is the public write functions

// helper func to shift data in WAD file
// it can create or close gaps in the WAD
int Wad::shiftData(uint32_t offset, int shift) {
    // POSIX fstat() used to get entire file size
    struct stat fileStat;
    fstat(this->wadFd, &fileStat);
    int fileSize = fileStat.st_size;
    if (offset > (uint32_t)fileSize) {
        return -1;
    }
    // Amount of data to move
    int moveSize = fileSize - offset;
    if (moveSize <= 0) {
        // shifting at or near the end, so we can truncate the file using POSIX ftruncate to set new size
        ftruncate(this->wadFd, fileSize + shift);
        return 0;
    }
    // read data that will be moved
    vector<char> bufferTemp(moveSize);
    ssize_t numRead = pread(this->wadFd, bufferTemp.data(), moveSize, offset);
    if (numRead != moveSize) {
        return -1;
    }
    // write data at new offset
    ssize_t numWritten = pwrite(this->wadFd, bufferTemp.data(), moveSize, offset + shift);
    if (numWritten != moveSize) {
        return -1;
    }
    return 0;
}
// helper to get index of parent directory's _END marker
int Wad::getParentEndIndex(WadNode* parent) {
    // parent is root, so just before end of list
    if (parent == this->rootNode) {
        return this->wadHeader.numDescriptors;
    }
    string endName = parent->name + "_END";
    // start iterating after parent _START marker
    for (int i = parent->descriptorIndex + 1; i < (int)this->wadHeader.numDescriptors; ++i) {
        WadDescriptor desc;
        pread(this->wadFd, &desc, sizeof(WadDescriptor), this->wadHeader.descriptorOffset + (i * sizeof(WadDescriptor)));
        string nameString(desc.name, 8);
        size_t nullPosition = nameString.find('\0');
        if (nullPosition != string::npos) {
            nameString = nameString.substr(0, nullPosition);
        }
        // return index of _END Marker
        if (nameString == endName) {
            return i;
        }
    }
    return -1;
}
// func to create new empty directory given a path
void Wad::createDirectory(const string &path) {
    string cleanPath = path;
    if (!cleanPath.empty() && cleanPath.back() == '/') {
        // remove a trailing '/'
        cleanPath.pop_back();
    }
    // rfind is a reverse find, which can be used to get the parent path and directory name
    size_t lastSlash = cleanPath.rfind('/');
    if (lastSlash == string::npos) {
        return;
    }
    string parentPath = (lastSlash == 0) ? "/" : cleanPath.substr(0, lastSlash);
    string newDirName = cleanPath.substr(lastSlash + 1);
    if (newDirName.length() > 2) {
        return;
    }
    WadNode* parent = getNode(parentPath);
    if (parent == nullptr || !parent->isDirectory) {
        return;
    }
    // cant create directories inside of map markers
    if (parent->name.length() == 4 && parent->name[0] == 'E' && parent->name[2] == 'M') {
        return;
    }
    // use helper to find where to insert descriptors
    int insertIndex = getParentEndIndex(parent);
    if (insertIndex == -1) {
        return;
    }
    uint32_t insertOffset = this->wadHeader.descriptorOffset + (insertIndex * sizeof(WadDescriptor));
    // space and creation for start and end descriptors, also update indices
    shiftData(insertOffset, sizeof(WadDescriptor) * 2);
    updateDescriptorIndices(this->rootNode, insertIndex, 2);
    WadDescriptor startDesc = {0};
    WadDescriptor endDesc = {0};
    string startName = newDirName + "_START";
    string endName = newDirName + "_END";
    // copy in the names
    memset(startDesc.name, 0, 8);
    for (int i = 0; i < 8 && i < (int)startName.length(); ++i) {
        startDesc.name[i] = startName[i];
    }
    memset(endDesc.name, 0, 8);
    for (int i = 0; i < 8 && i < (int)endName.length(); ++i) {
        endDesc.name[i] = endName[i];
    }
    // use POSIX pwrite() to write in new descriptors with the data gap
    pwrite(this->wadFd, &startDesc, sizeof(WadDescriptor), insertOffset);
    pwrite(this->wadFd, &endDesc, sizeof(WadDescriptor), insertOffset + sizeof(WadDescriptor));
    // update wad header
    this->wadHeader.numDescriptors += 2;
    pwrite(this->wadFd, &this->wadHeader, sizeof(WadHeader), 0);
    // update the filesystem tree
    WadNode* newDirNode = new WadNode(newDirName, true, parent);
    newDirNode->descriptorIndex = insertIndex;
    parent->children.push_back(newDirNode);
}
// func to create empty new file
void Wad::createFile(const string &path) {
    string cleanPath = path;
    if (!cleanPath.empty() && cleanPath.back() == '/') {
        cleanPath.pop_back();
    }
    // rfind for parent path and new name
    size_t lastSlash = cleanPath.rfind('/');
    if (lastSlash == string::npos) {
        return;
    }
    string parentPath = (lastSlash == 0) ? "/" : cleanPath.substr(0, lastSlash);
    string newFileName = cleanPath.substr(lastSlash + 1);
    if (newFileName.length() > 8) {
        return;
    }
    // check if it matches map marker format
    if (newFileName.length() == 4 && newFileName[0] == 'E' && isdigit(newFileName[1]) && newFileName[2] == 'M' && isdigit(newFileName[3])) {
        // shouldn't have this for file name
        return;
    }
    WadNode* parent = getNode(parentPath);
    if (parent == nullptr || !parent->isDirectory) {
        return;
    }
    if (parent->name.length() == 4 && parent->name[0] == 'E' && parent->name[2] == 'M') {
        return;
    }
    // Find where to insert, shift data for one descriptor, create new descriptor, and copy name
    int insertIndex = getParentEndIndex(parent);
    if (insertIndex == -1) {
        return;
    }
    uint32_t insertOffset = this->wadHeader.descriptorOffset + (insertIndex * sizeof(WadDescriptor));
    shiftData(insertOffset, sizeof(WadDescriptor));
    updateDescriptorIndices(this->rootNode, insertIndex, 1);
    WadDescriptor fileDesc = {0,0};
    memset(fileDesc.name, 0, 8);
    for (int i = 0; i < 8 && i < (int)newFileName.length(); ++i) {
        fileDesc.name[i] = newFileName[i];
    }
    // write descriptor and update WAD header
    pwrite(this->wadFd, &fileDesc, sizeof(WadDescriptor), insertOffset);
    this->wadHeader.numDescriptors += 1;
    pwrite(this->wadFd, &this->wadHeader, sizeof(WadHeader), 0);
    // update tree
    WadNode* newFileNode = new WadNode(newFileName, 0, 0, parent, insertIndex);
    parent->children.push_back(newFileNode);
}
// func to write data from byffer to new file
int Wad::writeToFile(const string &path, const char *buffer, int length, int offset) {
    WadNode* node = getNode(path);
    // only write to empty files
    if (node == nullptr) {
        return 0;
    }
    if (node->isDirectory) {
        return -1;
    }
    if (node->wadLength > 0 || offset != 0) {
        return 0;
    }
    // data lump placed before descriptor list, and then shift this list forward by length to make space
    uint32_t newLumpOffset = this->wadHeader.descriptorOffset;
    shiftData(this->wadHeader.descriptorOffset, length);
    // write lump data
    ssize_t numWritten = pwrite(this->wadFd, buffer, length, newLumpOffset);
    if (numWritten != length) {
        return -1;
    }
    // new offset of descriptor after shift
    uint32_t newDescriptorOffset = this->wadHeader.descriptorOffset + length;
    uint32_t descUpdatePosition = newDescriptorOffset + (node->descriptorIndex * sizeof(WadDescriptor));
    // write in new lump offset and length into descriptor
    uint32_t newLength = (uint32_t)length;
    pwrite(this->wadFd, &newLumpOffset, sizeof(uint32_t), descUpdatePosition);
    pwrite(this->wadFd, &newLength, sizeof(uint32_t), descUpdatePosition + sizeof(uint32_t));
    // wad header update with new offset for descriptor
    this->wadHeader.descriptorOffset = newDescriptorOffset;
    pwrite(this->wadFd, &this->wadHeader, sizeof(WadHeader), 0);
    // update the wad node
    node->wadOffset = newLumpOffset;
    node->wadLength = newLength;
    return (int)numWritten;
}