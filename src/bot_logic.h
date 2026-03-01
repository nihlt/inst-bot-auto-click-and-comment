#pragma once
#include <iostream>
#include <vector>
#include <thread>
#include <chrono>
#include <atomic>
#include <string>
#include <fstream>
#include <windows.h> // For GetAsyncKeyState
#include <cmath>     // For cos, sin
#include "screen_capturer.h"
#include "vision.h"
#include "input_simulator.h"
#include "bmp_utils.h"

enum class BotState {
    SCROLLING,
    ANALYZING,
    ALIGNING,
    CONFIRMING_TARGET,
    ACTION,
    WAITING_AI,
    TYPING_COMMENT,
    COOLDOWN
};

enum class ActionType {
    LIKE_AND_COMMENT, // 60%
    LIKE_ONLY,        // 20%
    COMMENT_ONLY,     // 10%
    SKIP              // 10%
};

class InstaBot {
public:
    InstaBot() : is_running(false), target_x_corridor(-1) {}

    void Start() {
        try {
            std::cout << "[bot] loading templates...\n";
            likeTmpl = LoadBMP("assets/like.bmp");
            // likeTmpl = LoadBMP("assets/like_filled.bmp");
            commTmpl = LoadBMP("assets/comm.bmp");
            addCommTmpl = LoadBMP("assets/add_comm.bmp");
            
            is_running = true;
            std::cout << "\n======================================================\n";
            std::cout << " [bot] started. press '~' (tilde) to pause\n";
            std::cout << " [bot] press 's' to skip target & reset tracking (roi)\n";
            std::cout << "======================================================\n\n";
            StateLoop();
        } catch (const std::exception& e) {
            std::cerr << "[error] bot failed to start: " << e.what() << "\n";
        }
    }

    void Stop() {
        if (is_running) {
            is_running = false;
            std::cout << "\n[bot] kill switch activated. stopping...\n";
        }
    }

private:
    std::atomic<bool> is_running;
    BotState current_state = BotState::ANALYZING;
    std::chrono::steady_clock::time_point last_post_seen_time;
    
    ImageInfo likeTmpl;
    ImageInfo commTmpl;
    ImageInfo addCommTmpl;
    ScreenCapturer capturer;

    int target_x_corridor;
    Point last_found_point;

    // variables for non-blocking time tracking
    std::chrono::steady_clock::time_point cooldown_start;
    std::chrono::steady_clock::time_point ai_wait_start;
    std::string current_comment;
    ActionType current_action;

    void CheckForPause() {
        if (GetAsyncKeyState(VK_OEM_3) & 0x8000) {
            std::cout << "\n[bot] paused. press '1' to resume or close the console to exit...\n";
            std::this_thread::sleep_for(std::chrono::milliseconds(300));
            
            auto pause_start = std::chrono::steady_clock::now();
            bool paused = true;
            while (paused && is_running) {
                if (GetAsyncKeyState('1') & 0x8000) {
                    std::cout << "[bot] resuming...\n";
                    paused = false;
                    std::this_thread::sleep_for(std::chrono::milliseconds(300));
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
            
            auto pause_duration = std::chrono::steady_clock::now() - pause_start;
            cooldown_start += pause_duration;
            ai_wait_start += pause_duration;
        }
    }

    long long GetElapsedMs(std::chrono::steady_clock::time_point start) {
        auto now = std::chrono::steady_clock::now();
        return std::chrono::duration_cast<std::chrono::milliseconds>(now - start).count();
    }

    void StateLoop() {
        while (is_running) {
            CheckForPause();

            if (GetAsyncKeyState('S') & 0x8000) {
                std::cout << "\n[bot] skip pressed. forgetting target and resetting roi...\n";
                target_x_corridor = -1;
                current_state = BotState::SCROLLING;
                std::this_thread::sleep_for(std::chrono::milliseconds(300));
            }

            switch (current_state) {
                case BotState::SCROLLING: {
                    std::cout << "[bot] scrolling down...\n";
                    PerformScrollBlocking(); 
                    
                    cooldown_start = std::chrono::steady_clock::now();
                    current_state = BotState::ANALYZING;
                    break;
                }
                
                case BotState::ANALYZING: {
                    if (GetElapsedMs(cooldown_start) < 100) {
                        break; 
                    }

                    if (AnalyzeScreen()) {
                        last_post_seen_time = std::chrono::steady_clock::now();
                        current_state = BotState::ALIGNING;
                    } else {
                        // timeout check (if no posts for a long time - frozen or some popup opened)
                        if (GetElapsedMs(last_post_seen_time) > 8000) { // 8 seconds limit
                            std::cout << "\n[bot] idle timeout (8s). pressing escape to clear screen...\n";
                            InputSimulator::PressKey(VK_ESCAPE);
                            std::this_thread::sleep_for(std::chrono::milliseconds(1000));
                            last_post_seen_time = std::chrono::steady_clock::now(); // reset timer
                        }
                        
                        current_state = BotState::SCROLLING;
                    }
                    break;
                }
                
                case BotState::ALIGNING: {
                    std::cout << "[bot] target found. aligning...\n";
                    // make the same micro-scroll as usual
                    INPUT input = {0};
                    input.type = INPUT_MOUSE;
                    input.mi.dwFlags = MOUSEEVENTF_WHEEL;
                    input.mi.mouseData = (DWORD)-100;
                    SendInput(1, &input, sizeof(INPUT));
                    
                    // wait for the page to scroll
                    std::this_thread::sleep_for(std::chrono::milliseconds(500));
                    
                    // search for the like again (it changed coordinates)
                    if (AnalyzeScreen()) {
                        if (target_x_corridor == -1) {
                            // first successful like - require confirmation
                            current_state = BotState::CONFIRMING_TARGET;
                        } else {
                            // we already know the right column, so accept automatically
                            current_state = BotState::ACTION;
                        }
                    } else {
                        // if the like disappeared after alignment (e.g. covered by something), scroll further
                        current_state = BotState::SCROLLING;
                    }
                    break;
                }
                
                case BotState::CONFIRMING_TARGET: {
                    int cx = last_found_point.x + (likeTmpl.width / 2);
                    int cy = last_found_point.y + (likeTmpl.height / 2);
                    
                    std::cout << "\n[bot] ----------------------------------------\n";
                    std::cout << "[bot] target found! waiting for user confirmation.\n";
                    std::cout << "[bot] press '+' to confirm.\n";
                    std::cout << "[bot] press '-' to reject.\n";
                    std::cout << "[bot] ----------------------------------------\n";
                    
                    double angle = 0.0;
                    int radius = 30;
                    bool decisionMade = false;
                    
                    while (is_running && !decisionMade) {
                        CheckForPause();
                        
                        // circle the cursor around the like
                        int px = cx + (int)(radius * cos(angle));
                        int py = cy + (int)(radius * sin(angle));
                        SetCursorPos(px, py);
                        
                        angle += 0.2;
                        if (angle > 6.28) angle = 0;
                        
                        // '+' keys
                        if ((GetAsyncKeyState(VK_ADD) & 0x8000) || (GetAsyncKeyState(VK_OEM_PLUS) & 0x8000)) {
                            std::cout << "[bot] plus pressed. target confirmed.\n";
                            current_state = BotState::ACTION;
                            decisionMade = true;
                            std::this_thread::sleep_for(std::chrono::milliseconds(300));
                        }
                        
                        // '-' keys
                        if ((GetAsyncKeyState(VK_SUBTRACT) & 0x8000) || (GetAsyncKeyState(VK_OEM_MINUS) & 0x8000)) {
                            std::cout << "[bot] minus pressed. target rejected. skipping...\n";
                            target_x_corridor = -1;
                            current_state = BotState::SCROLLING;
                            decisionMade = true;
                            std::this_thread::sleep_for(std::chrono::milliseconds(300));
                            InputSimulator::MoveMouseHumanLike(cx + 300, cy); // move mouse away
                        }
                        
                        std::this_thread::sleep_for(std::chrono::milliseconds(20)); // cursor rotation speed
                    }
                    break;
                }
                
                case BotState::ACTION: {
                    PerformAction();
                    break;
                }
                
                case BotState::WAITING_AI: {
                    // if AI hangs for > 20 seconds, ignore and move on
                    if (GetElapsedMs(ai_wait_start) > 20000) {
                        std::cerr << "[error] ai generation timed out. skipping...\n";
                        cooldown_start = std::chrono::steady_clock::now();
                        current_state = BotState::COOLDOWN;
                        break;
                    }

                    // check if file is ready
                    std::ifstream infile("comment_output.txt");
                    if (infile.good()) {
                        std::getline(infile, current_comment);
                        infile.close();
                        std::remove("comment_output.txt"); // delete immediately
                        
                        if (!current_comment.empty()) {
                            std::cout << "[bot] ai comment received: " << current_comment << "\n";
                            current_state = BotState::TYPING_COMMENT;
                        } else {
                            cooldown_start = std::chrono::steady_clock::now();
                            current_state = BotState::COOLDOWN;
                        }
                    }
                    break;
                }

                case BotState::TYPING_COMMENT: {
                    std::cout << "[bot] typing comment...\n";
                    InputSimulator::TypeText(current_comment);
                    
                    // pause after sending (so instagram has time to publish)
                    std::this_thread::sleep_for(std::chrono::milliseconds(2500));
                    
                    std::cout << "[bot] pressing escape to return to feed...\n";
                    InputSimulator::PressKey(VK_ESCAPE);
                    
                    // pause before moving to the next post
                    std::this_thread::sleep_for(std::chrono::milliseconds(1000));
                    
                    // move to cooldown
                    cooldown_start = std::chrono::steady_clock::now();
                    current_state = BotState::COOLDOWN;
                    break;
                }
                
                case BotState::COOLDOWN: {
                    // non-blocking wait for 2.5s after like (to avoid spamming)
                    if (GetElapsedMs(cooldown_start) >= 2500) {
                        current_state = BotState::SCROLLING;
                    }
                    break;
                }
            }
            
            // if we don't sleep at all, while loop will run a million times a second and burn CPU.
            // sleep 10ms. small enough to react instantly to keys.
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        std::cout << "[bot] shutting down gracefully. goodbye!\n";
    }

    void PerformScrollBlocking() {
        INPUT input = {0};
        input.type = INPUT_MOUSE;
        input.mi.dwFlags = MOUSEEVENTF_WHEEL;
        input.mi.mouseData = (DWORD)-100; // micro-scroll
        
        // randomize scroll distance (how far we scroll at once)
        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_int_distribution<> scrollDist(1, 4); // from 1 to 4 micro-steps
        
        int steps = scrollDist(gen);
        
        // randomize delay between micro-steps (imitate finger speed)
        std::uniform_int_distribution<> delayDist(15, 60); 

        for(int i = 0; i < steps; ++i) {
            CheckForPause();
            if (!is_running) break;
            SendInput(1, &input, sizeof(INPUT));
            std::this_thread::sleep_for(std::chrono::milliseconds(delayDist(gen))); 
        }
    }

    bool AnalyzeScreen() {
        std::cout << "[bot] analyzing screen for targets...\n";
        auto screen = capturer.CaptureScreen();
        
        Rect searchArea = {0, 0, -1, -1};
        if (target_x_corridor != -1) {
            // IMPORTANT! Right bound must be X + template_width + tolerance
            // If we don't add likeTmpl.width, search area will be narrower than the icon itself,
            // and SAD algorithm in vision.h will instantly return {-1, -1}, breaking subsequent searches.
            searchArea = {target_x_corridor - 10, 0, target_x_corridor + likeTmpl.width + 10, screen.height};
            std::cout << "[bot]   > roi active (corridor x: " << target_x_corridor << ")\n";
        }

        Point found = VisionManager::FindTemplate(screen, likeTmpl, 5, searchArea);
        
        if (found.x != -1) {
            last_found_point = found;
            if (target_x_corridor == -1) target_x_corridor = found.x;
            return true;
        }
        return false;
    }

    void CaptureAndSavePost(int likeX, int likeY) {
        std::cout << "[bot]   > capturing post image...\n";
        
        int cropWidth = 900;
        int cropHeight = 900;
        int startY = 100;
        int startX = std::max(0, 0);
        
        ImageInfo postImage = capturer.CaptureRegion(startX, startY, cropWidth, cropHeight);
        
        try {
            SaveAsBMP(postImage, "current_post.bmp");
            std::cout << "[bot]   > post saved as current_post.bmp successfully.\n";
        } catch (const std::exception& e) {
            std::cerr << "[error] > failed to save post image: " << e.what() << "\n";
        }
    }

    void PerformAction() {
        std::cout << "[bot] target found! deciding behavior...\n";
        
        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_int_distribution<> actionDist(1, 100);
        int roll = actionDist(gen);
        
        if (roll <= 60) {
            current_action = ActionType::LIKE_AND_COMMENT;
            std::cout << "[bot] strategy: like & comment (60%)\n";
        } else if (roll <= 80) {
            current_action = ActionType::LIKE_ONLY;
            std::cout << "[bot] strategy: like only (20%)\n";
        } else if (roll <= 90) {
            current_action = ActionType::COMMENT_ONLY;
            std::cout << "[bot] strategy: comment only (10%)\n";
        } else {
            current_action = ActionType::SKIP;
            std::cout << "[bot] strategy: skip (10%)\n";
        }
        
        std::uniform_int_distribution<> thinkDist(1000, 4000);
        int thinkMs = thinkDist(gen);
        std::cout << "[bot] human hesitation... waiting " << thinkMs << " ms.\n";
        
        for (int i = 0; i < thinkMs; i += 100) {
            CheckForPause();
            if (!is_running) return;
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        
        if (current_action == ActionType::SKIP) {
            std::cout << "[bot] skipping post.\n";
            target_x_corridor = -1;
            last_found_point = {-1, -1};
            cooldown_start = std::chrono::steady_clock::now();
            current_state = BotState::COOLDOWN;
            return;
        }
        
        int clickX = last_found_point.x + (likeTmpl.width / 2);
        int clickY = last_found_point.y + (likeTmpl.height / 2);

        if (current_action == ActionType::LIKE_AND_COMMENT || current_action == ActionType::LIKE_ONLY) {
            InputSimulator::MoveMouseHumanLike(clickX, clickY);
            
            CheckForPause();
            if (!is_running) return;
            
            InputSimulator::LeftClick(); 
        }

        if (current_action == ActionType::LIKE_AND_COMMENT || current_action == ActionType::COMMENT_ONLY) {
            std::cout << "[bot] looking for comment icon...\n";
            auto screen = capturer.CaptureScreen();
            Rect iconRect = {
                std::max(0, last_found_point.x),
                std::max(0, last_found_point.y - 15),
                std::min(screen.width, last_found_point.x + 250),
                std::min(screen.height, last_found_point.y + likeTmpl.height + 15)
            };
            
            Point commIcon = VisionManager::FindTemplate(screen, commTmpl, 5, iconRect);
            if (commIcon.x != -1) {
                int cx = commIcon.x + (commTmpl.width / 2);
                int cy = commIcon.y + (commTmpl.height / 2);
                InputSimulator::MoveMouseHumanLike(cx, cy);
                InputSimulator::LeftClick();
                
                // increased random delay for field and image loading (1500-2500ms)
                std::uniform_int_distribution<> uiDelay(1500, 2500);
                std::this_thread::sleep_for(std::chrono::milliseconds(uiDelay(gen)));
                
                std::cout << "[bot] taking screenshot for ai analysis...\n";
                CaptureAndSavePost(last_found_point.x, last_found_point.y);

                std::cout << "[bot] looking for 'add a comment' text field...\n";
                auto screen2 = capturer.CaptureScreen();
                Rect priorityRect = {
                    std::max(0, last_found_point.x - 100),
                    std::max(0, last_found_point.y - 100),
                    std::min(screen2.width, last_found_point.x + 800),
                    std::min(screen2.height, last_found_point.y + 800)
                };
                Point addCommField = VisionManager::FindTemplate(screen2, addCommTmpl, 2, priorityRect);
                if (addCommField.x == -1) {
                    Rect fullScreen = {0, 0, screen2.width, screen2.height};
                    addCommField = VisionManager::FindTemplate(screen2, addCommTmpl, 2, fullScreen);
                }
                
                if (addCommField.x != -1) {
                    int fx = addCommField.x + (addCommTmpl.width / 2);
                    int fy = addCommField.y + (addCommTmpl.height / 2);
                    InputSimulator::MoveMouseHumanLike(fx, fy);
                    InputSimulator::LeftClick(); 
                    std::this_thread::sleep_for(std::chrono::milliseconds(300));
                    
                    std::uniform_int_distribution<> offX(50, 500);
                    int idleX = std::max(0, last_found_point.x) + offX(gen);
                    InputSimulator::MoveMouseHumanLike(idleX, GetSystemMetrics(SM_CYSCREEN)/2);

                    ai_wait_start = std::chrono::steady_clock::now();
                    current_state = BotState::WAITING_AI;
                    std::cout << "[bot] state -> waiting_ai. checking for comment_output.txt...\n";
                    return; 
                } else {
                    std::cerr << "[error] could not find 'add a comment' text field. skipping...\n";
                }
            } else {
                 std::cerr << "[error] could not find the comment icon. skipping...\n";
            }
        }
        
        std::uniform_int_distribution<> offX(50, 500);
        int idleX = clickX + offX(gen);
        std::uniform_int_distribution<> offY(30, 400); 
        int idleY = clickY;
        int screenHeight = GetSystemMetrics(SM_CYSCREEN);
        if (clickY > screenHeight / 2) idleY -= offY(gen);
        else idleY += offY(gen);
        
        InputSimulator::MoveMouseHumanLike(idleX, idleY);

        cooldown_start = std::chrono::steady_clock::now();
        current_state = BotState::COOLDOWN;
        std::cout << "[BOT] State -> COOLDOWN.\n";
    }
};
