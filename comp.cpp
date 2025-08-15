#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <queue>
#include <map>
#include <memory>

// Use a map to store character frequencies. Key: character, Value: frequency.
using FrequencyMap = std::map<char, int>;
// Use a map to store the generated Huffman codes. Key: character, Value: binary code string.
using CodeMap = std::map<char, std::string>;

// --- Huffman Tree Node Structure ---
// Represents a node in the Huffman tree.
struct HuffmanNode {
    char data;          // The character stored in this node. '\0' for internal nodes.
    int frequency;      // Frequency of the character.
    
    // Pointers to the left and right children in the tree.
    // Using smart pointers (unique_ptr) to manage memory automatically.
    std::unique_ptr<HuffmanNode> left;
    std::unique_ptr<HuffmanNode> right;

    // Constructor for leaf nodes (which hold characters).
    HuffmanNode(char data, int frequency)
        : data(data), frequency(frequency), left(nullptr), right(nullptr) {}

    // Constructor for internal nodes (which connect other nodes).
    HuffmanNode(std::unique_ptr<HuffmanNode> l, std::unique_ptr<HuffmanNode> r)
        : data('\0'), frequency(l->frequency + r->frequency), left(std::move(l)), right(std::move(r)) {}
};

// --- Comparator for the Priority Queue ---
// The standard priority_queue in C++ is a max-heap. We need a min-heap
// to always get the nodes with the *lowest* frequency. This struct
// overloads the () operator to define the comparison logic for the heap.
struct CompareNodes {
    bool operator()(const std::unique_ptr<HuffmanNode>& a, const std::unique_ptr<HuffmanNode>& b) const {
        // Return true if 'a' should come after 'b' in the priority order.
        return a->frequency > b->frequency;
    }
};

// --- Core Huffman Algorithm Functions ---

/**
 * @brief Builds the Huffman Tree from character frequencies.
 * @param frequencies A map of characters to their frequencies.
 * @return A unique_ptr to the root of the completed Huffman Tree.
 */
std::unique_ptr<HuffmanNode> buildHuffmanTree(const FrequencyMap& frequencies) {
    // A min-priority queue to store tree nodes.
    // It will always keep the node with the lowest frequency at the top.
    std::priority_queue<std::unique_ptr<HuffmanNode>, std::vector<std::unique_ptr<HuffmanNode>>, CompareNodes> pq;

    // 1. Create a leaf node for each character and add it to the priority queue.
    for (const auto& pair : frequencies) {
        pq.push(std::make_unique<HuffmanNode>(pair.first, pair.second));
    }
    
    // Handle edge case of empty or single-character file
    if (pq.empty()) {
        return nullptr;
    }
    if (pq.size() == 1) {
        auto singleNode = std::move(const_cast<std::unique_ptr<HuffmanNode>&>(pq.top()));
        pq.pop();
        // Create a parent node to hold the single character node
        return std::make_unique<HuffmanNode>(std::move(singleNode), std::make_unique<HuffmanNode>('\0', 0));
    }


    // 2. Build the tree by merging nodes.
    // Loop until only one node remains in the queue (the root of the tree).
    while (pq.size() > 1) {
        // a. Extract the two nodes with the lowest frequencies.
        auto left = std::move(const_cast<std::unique_ptr<HuffmanNode>&>(pq.top()));
        pq.pop();
        auto right = std::move(const_cast<std::unique_ptr<HuffmanNode>&>(pq.top()));
        pq.pop();

        // b. Create a new internal node with these two nodes as children.
        // The frequency of the new node is the sum of its children's frequencies.
        auto parent = std::make_unique<HuffmanNode>(std::move(left), std::move(right));
        
        // c. Add the new internal node back to the priority queue.
        pq.push(std::move(parent));
    }

    // The last remaining node is the root of the Huffman tree.
    return std::move(const_cast<std::unique_ptr<HuffmanNode>&>(pq.top()));
}

/**
 * @brief Generates Huffman codes by traversing the Huffman tree.
 * @param root The root of the Huffman tree.
 * @param code The current binary code being built.
 * @param huffmanCodes A map to store the generated codes.
 */
void generateCodes(const HuffmanNode* root, const std::string& code, CodeMap& huffmanCodes) {
    if (!root) {
        return;
    }

    // If it's a leaf node, we have found the code for a character.
    if (root->data != '\0') {
        huffmanCodes[root->data] = code;
        return;
    }

    // Recursively traverse the tree.
    // Go left, append '0' to the code.
    generateCodes(root->left.get(), code + "0", huffmanCodes);
    // Go right, append '1' to the code.
    generateCodes(root->right.get(), code + "1", huffmanCodes);
}

// --- File Compression and Decompression ---

/**
 * @brief Compresses an input file and writes to an output file.
 * @param inputFilePath Path to the source text file.
 * @param outputFilePath Path to write the compressed file.
 */
void compressFile(const std::string& inputFilePath, const std::string& outputFilePath) {
    // 1. Read the input file and count character frequencies.
    std::ifstream inputFile(inputFilePath, std::ios::binary);
    if (!inputFile) {
        std::cerr << "Error: Cannot open input file: " << inputFilePath << std::endl;
        return;
    }

    FrequencyMap frequencies;
    char c;
    while (inputFile.get(c)) {
        frequencies[c]++;
    }
    inputFile.close();
    
    if (frequencies.empty()) {
        std::cout << "Input file is empty. Nothing to compress." << std::endl;
        // Create an empty output file
        std::ofstream(outputFilePath, std::ios::binary).close();
        return;
    }

    // 2. Build the Huffman tree and generate codes.
    auto root = buildHuffmanTree(frequencies);
    CodeMap huffmanCodes;
    generateCodes(root.get(), "", huffmanCodes);

    // 3. Write the compressed data to the output file.
    std::ofstream outputFile(outputFilePath, std::ios::binary);
    if (!outputFile) {
        std::cerr << "Error: Cannot open output file: " << outputFilePath << std::endl;
        return;
    }

    // a. Write the header: the frequency map. This is crucial for decompression.
    // The decompressor needs this to rebuild the exact same Huffman tree.
    int mapSize = frequencies.size();
    outputFile.write(reinterpret_cast<const char*>(&mapSize), sizeof(mapSize));
    for (const auto& pair : frequencies) {
        outputFile.write(&pair.first, sizeof(pair.first));
        outputFile.write(reinterpret_cast<const char*>(&pair.second), sizeof(pair.second));
    }

    // b. Re-read the input file and write the corresponding Huffman codes.
    inputFile.open(inputFilePath, std::ios::binary);
    std::string encodedString;
    while (inputFile.get(c)) {
        encodedString += huffmanCodes[c];
    }
    inputFile.close();

    // c. Handle bit-level writing.
    // For simplicity, we are writing bytes. We need to pad the last byte if needed.
    // This is a simplified approach. A more advanced version would use a bitset.
    unsigned char buffer = 0;
    int bitsInBufer = 0;
    for (char bit : encodedString) {
        buffer = (buffer << 1) | (bit - '0');
        bitsInBufer++;
        if (bitsInBufer == 8) {
            outputFile.write(reinterpret_cast<const char*>(&buffer), sizeof(buffer));
            buffer = 0;
            bitsInBufer = 0;
        }
    }

    // Write any remaining bits in the buffer.
    if (bitsInBufer > 0) {
        buffer <<= (8 - bitsInBufer); // Pad with zeros
        outputFile.write(reinterpret_cast<const char*>(&buffer), sizeof(buffer));
    }
    
    outputFile.close();
    std::cout << "File compressed successfully!" << std::endl;
}

/**
 * @brief Decompresses an input file and writes to an output file.
 * @param inputFilePath Path to the compressed file.
 * @param outputFilePath Path to write the decompressed text file.
 */
void decompressFile(const std::string& inputFilePath, const std::string& outputFilePath) {
    // 1. Open the compressed file.
    std::ifstream inputFile(inputFilePath, std::ios::binary);
    if (!inputFile) {
        std::cerr << "Error: Cannot open input file: " << inputFilePath << std::endl;
        return;
    }

    // 2. Read the header (frequency map) from the file.
    FrequencyMap frequencies;
    int mapSize;
    inputFile.read(reinterpret_cast<char*>(&mapSize), sizeof(mapSize));
    
    // Handle empty compressed file
    if (inputFile.gcount() == 0) {
        std::cout << "Compressed file is empty. Decompression results in an empty file." << std::endl;
        std::ofstream(outputFilePath, std::ios::binary).close();
        return;
    }

    for (int i = 0; i < mapSize; ++i) {
        char character;
        int frequency;
        inputFile.read(&character, sizeof(character));
        inputFile.read(reinterpret_cast<char*>(&frequency), sizeof(frequency));
        frequencies[character] = frequency;
    }

    // 3. Rebuild the Huffman tree from the frequencies.
    auto root = buildHuffmanTree(frequencies);
    if (!root) {
        std::cerr << "Error: Failed to build Huffman tree from file header." << std::endl;
        return;
    }

    // 4. Read the rest of the file and decompress.
    std::ofstream outputFile(outputFilePath, std::ios::binary);
    if (!outputFile) {
        std::cerr << "Error: Cannot open output file: " << outputFilePath << std::endl;
        return;
    }

    // Calculate total number of characters in original file
    long long totalChars = 0;
    for(const auto& pair : frequencies) {
        totalChars += pair.second;
    }

    HuffmanNode* currentNode = root.get();
    char byte;
    long long charsWritten = 0;
    while (inputFile.get(byte) && charsWritten < totalChars) {
        // Process each bit in the byte.
        for (int i = 7; i >= 0 && charsWritten < totalChars; --i) {
            int bit = (byte >> i) & 1;
            if (bit == 0) {
                currentNode = currentNode->left.get();
            } else {
                currentNode = currentNode->right.get();
            }

            // If we reached a leaf node, we found a character.
            if (currentNode->left == nullptr && currentNode->right == nullptr) {
                outputFile.put(currentNode->data);
                charsWritten++;
                currentNode = root.get(); // Reset to the root for the next character.
            }
        }
    }

    inputFile.close();
    outputFile.close();
    std::cout << "File decompressed successfully!" << std::endl;
}

// --- Main Function ---
void printUsage() {
    std::cout << "Usage:" << std::endl;
    std::cout << "  compressor -c <input_file> <output_file>   (to compress)" << std::endl;
    std::cout << "  compressor -d <input_file> <output_file>   (to decompress)" << std::endl;
}

int main(int argc, char* argv[]) {
    // Check for the correct number of command-line arguments.
    if (argc != 4) {
        printUsage();
        return 1;
    }

    std::string mode = argv[1];
    std::string inputFile = argv[2];
    std::string outputFile = argv[3];

    if (mode == "-c") {
        compressFile(inputFile, outputFile);
    } else if (mode == "-d") {
        decompressFile(inputFile, outputFile);
    } else {
        std::cerr << "Error: Invalid mode '" << mode << "'" << std::endl;
        printUsage();
        return 1;
    }

    return 0;
}
