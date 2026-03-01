#pragma once
#include "bmp_utils.h"
#include <vector>
#include <cstdint>
#include <cmath>
#include <limits>
#include <iostream>
#include <thread>
#include <atomic>
#include <mutex>

struct Point {
    int x;
    int y;
};

struct Rect {
    int left, top, right, bottom;
};

class VisionManager {
public:
    static Point FindTemplate(
        const ImageInfo& screen,
        const ImageInfo& templateImg,
        int maxErrorPercentage = 30, // 30% max error = minimum 70% confidence
        Rect searchArea = {0, 0, -1, -1}
    ) {
        if (searchArea.right == -1) searchArea.right = screen.width;
        if (searchArea.bottom == -1) searchArea.bottom = screen.height;

        int startX = std::max(0, searchArea.left);
        int startY = std::max(0, searchArea.top);
        int endX = std::min(screen.width - templateImg.width, searchArea.right - templateImg.width);
        int endY = std::min(screen.height - templateImg.height, searchArea.bottom - templateImg.height);

        if (endX < startX || endY < startY) return {-1, -1};

        int numThreads = std::thread::hardware_concurrency();
        if (numThreads == 0) numThreads = 4;
        std::vector<std::thread> threads;

        struct ThreadResult {
            int x = -1;
            int y = -1;
        };
        std::vector<ThreadResult> results(numThreads);

        std::atomic<bool> foundAny(false);

        int totalSearchRows = endY - startY + 1;
        int rowsPerThread = totalSearchRows / numThreads;
        
        // max allowed error measured in color deviation (0-255 per rgb channel)
        int64_t maxAllowedError = (int64_t)255 * 3 * templateImg.width * templateImg.height * maxErrorPercentage / 100;

        for (int t = 0; t < numThreads; ++t) {
            int threadStartY = startY + t * rowsPerThread;
            int threadEndY = (t == numThreads - 1) ? endY : (threadStartY + rowsPerThread - 1);

            threads.emplace_back([&, t, threadStartY, threadEndY, startX, endX]() {
                // scan from bottom to top (first found will be the lowest in this thread)
                for (int y = threadEndY; y >= threadStartY; --y) {
                    // global exit: if a thread below us already found the like, no need to search further
                    if (foundAny.load() && t < numThreads - 1) {
                         // shortcut optimization
                    }

                    // scan from right to left
                    for (int x = endX; x >= startX; --x) {
                        int64_t currentDifference = 0;
                        
                        for (int ty = 0; ty < templateImg.height; ++ty) {
                            for (int tx = 0; tx < templateImg.width; ++tx) {
                                int screenIdx = ((y + ty) * screen.width + (x + tx)) * 4;
                                int templateIdx = (ty * templateImg.width + tx) * 4;

                                for (int c = 0; c < 3; ++c) { 
                                    int diff = screen.pixels[screenIdx + c] - templateImg.pixels[templateIdx + c];
                                    currentDifference += std::abs(diff);
                                }
                            }
                            if (currentDifference > maxAllowedError) break; // discard false positives early
                        }

                        if (currentDifference <= maxAllowedError) {
                            // since we go from bottom to top, the first match is the absolute lowest for this thread
                            results[t].x = x;
                            results[t].y = y;
                            foundAny = true;
                            return; // break thread, no lower option exists here
                        }
                    }
                }
            });
        }

        for (auto& t : threads) t.join();
        
        // since threads are split horizontally:
        // thread [numThreads - 1] searched the lowest part of the screen
        // thread [0] searched the highest. 
        // read results starting from the bottom!
        for (int t = numThreads - 1; t >= 0; --t) {
            if (results[t].x != -1) {
                return {results[t].x, results[t].y}; // return the lowest found point
            }
        }
        
        return {-1, -1};
    }
};
