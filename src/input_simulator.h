#pragma once
#include <windows.h>
#include <thread>
#include <chrono>
#include <random>
#include <cmath>
#include <string>

class InputSimulator {
public:
    static void MoveMouseHumanLike(int targetX, int targetY) {
        POINT currentPos;
        GetCursorPos(&currentPos);

        std::random_device rd;
        std::mt19937 gen(rd());
        
        std::uniform_real_distribution<double> timeDist(0.67, 2.22);
        double totalDuration = timeDist(gen);

        // 1. calculate vector from start to target (P0 -> P3)
        double dx = targetX - currentPos.x;
        double dy = targetY - currentPos.y;
        double distance = std::sqrt(dx*dx + dy*dy);
        
        // normalized perpendicular vector (for curve bending)
        // if dx=0, dy=0, vector is zero (just a normal click)
        double perpX = distance > 0 ? -dy / distance : 0;
        double perpY = distance > 0 ? dx / distance : 0;

        // 2. generate random control points P1 and P2 for cubic bezier curve
        // make the bend (offset) proportional to distance (up to 25% of distance)
        std::uniform_real_distribution<double> offsetDist(-distance * 0.25, distance * 0.25);
        double p1_offset = offsetDist(gen);
        double p2_offset = offsetDist(gen);
        
        // P1 lies around 33% of the way, shifted sideways
        int p1X = currentPos.x + dx * 0.33 + perpX * p1_offset;
        // to avoid clicking the profile below, limit Y of control points (prevent deep dips)
        int p1Y = std::min((int)currentPos.y + (int)(dy * 0.33 + perpY * p1_offset), std::max((int)currentPos.y, targetY));

        // P2 lies around 66% of the way
        int p2X = currentPos.x + dx * 0.66 + perpX * p2_offset;
        int p2Y = std::min((int)currentPos.y + (int)(dy * 0.66 + perpY * p2_offset), std::max((int)currentPos.y, targetY));

        // move along the generated curve
        MoveBezier(currentPos.x, currentPos.y, p1X, p1Y, p2X, p2Y, targetX, targetY, totalDuration);
        
        // final 100% precise targeting
        SetCursorPos(targetX, targetY);
    }

    static void LeftClick() {
        INPUT input[2] = {0};
        input[0].type = INPUT_MOUSE;
        input[0].mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
        input[1].type = INPUT_MOUSE;
        input[1].mi.dwFlags = MOUSEEVENTF_LEFTUP;
        SendInput(2, input, sizeof(INPUT));
    }

    static void PressKey(WORD vKey) {
        INPUT input[2] = {0};
        input[0].type = INPUT_KEYBOARD;
        input[0].ki.wVk = vKey;
        input[1].type = INPUT_KEYBOARD;
        input[1].ki.wVk = vKey;
        input[1].ki.dwFlags = KEYEVENTF_KEYUP;
        SendInput(2, input, sizeof(INPUT));
    }

    static void TypeText(const std::string& utf8_text) {
        if (utf8_text.empty()) return;

        // convert UTF-8 string to UTF-16 (for cyrillic and emojis)
        int size_needed = MultiByteToWideChar(CP_UTF8, 0, &utf8_text[0], (int)utf8_text.size(), NULL, 0);
        std::wstring wstr(size_needed, 0);
        MultiByteToWideChar(CP_UTF8, 0, &utf8_text[0], (int)utf8_text.size(), &wstr[0], size_needed);

        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_int_distribution<> typingDelay(25, 85); // typing delay between keys
        std::uniform_int_distribution<> hesitationChance(1, 100);
        std::uniform_int_distribution<> hesitationDelay(200, 600);

        for (wchar_t wc : wstr) {
            // micro-pause like a living person hesitating over the next word (10% chance)
            if (hesitationChance(gen) <= 10) {
                std::this_thread::sleep_for(std::chrono::milliseconds(hesitationDelay(gen)));
            }
            
            INPUT input[2] = {0};
            
            // press (unicode)
            input[0].type = INPUT_KEYBOARD;
            input[0].ki.wScan = wc;
            input[0].ki.dwFlags = KEYEVENTF_UNICODE;
            
            // release
            input[1].type = INPUT_KEYBOARD;
            input[1].ki.wScan = wc;
            input[1].ki.dwFlags = KEYEVENTF_UNICODE | KEYEVENTF_KEYUP;
            
            SendInput(2, input, sizeof(INPUT));
            
            std::this_thread::sleep_for(std::chrono::milliseconds(typingDelay(gen)));
        }

        // delay before pressing enter
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        PressKey(VK_RETURN);
    }

private:
    static void MoveBezier(int p0X, int p0Y, int p1X, int p1Y, int p2X, int p2Y, int p3X, int p3Y, double duration) {
        auto startTime = std::chrono::steady_clock::now();
        
        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_real_distribution<double> eventChance(0.0, 1.0);
        std::uniform_int_distribution<> bigJitter(5, 20);
        std::uniform_int_distribution<> signDist(0, 1);

        auto lastEventTime = startTime;

        while (true) {
            auto now = std::chrono::steady_clock::now();
            auto elapsed = now - startTime;
            double rawT = std::chrono::duration<double>(elapsed).count() / duration;
            
            if (rawT >= 1.0) break;

            // smooth deceleration at the end (cubic easing)
            // t is our modified time on curve (starts fast, slows down at end)
            double t = 1.0 - std::pow(1.0 - rawT, 3);
            double u = 1.0 - t;

            // cubic bezier curve formula
            // B(t) = u^3*P0 + 3*u^2*t*P1 + 3*u*t^2*P2 + t^3*P3
            int curX = (int)(u*u*u*p0X + 3*u*u*t*p1X + 3*u*t*t*p2X + t*t*t*p3X);
            int curY = (int)(u*u*u*p0Y + 3*u*u*t*p1Y + 3*u*t*t*p2Y + t*t*t*p3Y);
            
            SetCursorPos(curX, curY);
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    }
};
