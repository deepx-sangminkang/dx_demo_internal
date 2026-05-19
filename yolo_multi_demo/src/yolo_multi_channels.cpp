#include <dxrt/inference_option.h>
#include <stddef.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <climits>  // INT_MAX, UINT_MAX, LLONG_MAX 등을 위해 추가
#include <sys/types.h>
#include <sys/stat.h>
#ifdef __linux
#include <sys/mman.h>
#include <unistd.h>
#endif

#include <string.h>
#include <errno.h>
#include <iostream>
#include <map>
#include <vector>
#include <cxxopts.hpp>
#include <opencv2/opencv.hpp>
#ifdef HAVE_OPENCV_FREETYPE
#include <opencv2/freetype.hpp>
#endif

#include "display.h"

#include "od.h"

#include <rapidjson/document.h>
#include <rapidjson/prettywriter.h>
#include <rapidjson/stringbuffer.h>

#include <utils/common_util.hpp>    
#include <dxrt/device_info_status.h>

#define DISPLAY_WINDOW_NAME "Object Detection"
#define EXPAND_WINDOW_NAME "Expand Window"
#define EXPAND_WINDOW 1

/* Tuning point */
#define INPUT_CAPTURE_PERIOD_MS 33

static bool g_full_screan = false;

/**
 * @brief AppConfig Definition
 *      application_type : 0 (single), 1 (multi)
 */
struct AppConfig
{
    int application_type;
    std::string model_path;
    std::string model_name;
    std::vector<std::pair<std::string, std::string>> video_sources;
    std::vector<int> pre_saved_frame_count;
    std::string display_label;

    int input_capture_period_ms;
    
    int board_width;
    int board_height;

    int is_show_fps;
    int is_fill_blank;
    int is_expand_mode;
    int is_fullsize_mode;

    int grid_cols;   // 0 = auto (ceil(sqrt(N)))
    int grid_rows;   // 0 = auto
    int num_devices; // for sidebar display
    float sidebar_font_scale; // 1.0 = default, <1.0 smaller, >1.0 larger
};

// pre/post parameter table
extern YoloParam yolov5s_320, yolov5s_512, yolov5s_640, 
yolov7_512, yolov7_640, yolov8_640, yolox_s_512, yolov5s_face_640, yolov3_512, yolov4_416,
yolov9_640, yolov5s_512_ppu, scrfd_face_640_ppu;
std::vector<YoloParam> yoloParams = {
    yolov5s_320,
    yolov5s_512,
    yolov5s_640,
    yolov7_512,
    yolov7_640,
    yolov8_640,
    yolox_s_512,
    yolov5s_face_640,
    yolov3_512,
    yolov4_416,
    yolov9_640,
    yolov5s_512_ppu,
    scrfd_face_640_ppu
};

const char* usage =
"yolo demo\n"
"  -c, --config        use config json file for run application\n"
"                      e.g. sudo yolo_multi -c _multi_od_.json -a \n"
"      --window_size    FPS by average over the last {window_size} seconds (default: 60)\n"
"                      e.g. sudo yolo_multi -c _multi_od_.json --window_size 60\n"
"  -h, --help          show help\n"
;

void help()
{
    std::cout << usage << std::endl;
}

int ApplicationJsonParser(std::string configPath, AppConfig* dst)
{
    std::ifstream ifs(configPath);
    DXRT_ASSERT(ifs.is_open(), "can't open " + configPath );
    std::string json((std::istreambuf_iterator<char>(ifs)), (std::istreambuf_iterator<char>()));
    rapidjson::Document doc;
    doc.Parse(json.c_str());
    rapidjson::StringBuffer buffer;
    rapidjson::PrettyWriter<rapidjson::StringBuffer> writer(buffer);
    doc.Accept(writer);
    std::cout << buffer.GetString() << std::endl;
    if(doc.IsObject())
    {   
        DXRT_ASSERT(doc.HasMember("usage"), "ERR. usage argument not placed");
        DXRT_ASSERT(doc["usage"].IsString(), "ERR. usage argument must be str");
        dst->application_type = std::string(doc["usage"].GetString()) == "multi" ? 1 : 0;

        DXRT_ASSERT(doc.HasMember("model_path"), "ERR. model_path argument not placed");
        DXRT_ASSERT(doc["model_path"].IsString(), "ERR. model_path argument must be str");
        dst->model_path = doc["model_path"].GetString();

        DXRT_ASSERT(doc.HasMember("model_name"), "ERR. model_name argument not placed");
        DXRT_ASSERT(doc["model_name"].IsString(), "ERR. model_name argument must be str");
        dst->model_name = doc["model_name"].GetString();

        DXRT_ASSERT(doc.HasMember("display_config"), "ERR. display_config argument not placed");
        DXRT_ASSERT(doc["display_config"].IsObject(), "ERR. display_config must be json object");

        const rapidjson::Value& displayConfig = doc["display_config"];
        
        DXRT_ASSERT(displayConfig.HasMember("display_label"), "ERR. display_label argument not placed");
        DXRT_ASSERT(displayConfig["display_label"].IsString(), "ERR. display_label must be str");
        dst->display_label = displayConfig["display_label"].GetString();

        if(!displayConfig.HasMember("output_width")) 
        {
            g_full_screan = true;
#ifdef __linux__
            std::ifstream graphics_info_file("/sys/class/graphics/fb0/virtual_size");
            if(!graphics_info_file)
            {
                std::cout << "Failed to open framebuffer info, It will be set FHD size" << std::endl;
                dst->board_width = 1920;
                dst->board_height = 1080;
            }
            else 
            {
                int graphics_info_w, graphics_info_h;
                char comma;
                graphics_info_file >> graphics_info_w >> comma >> graphics_info_h;
                dst->board_width = graphics_info_w;
                dst->board_height = graphics_info_h;
            }
#elif _WIN32
            dst->board_width = GetSystemMetrics(SM_CXSCREEN);
            dst->board_height = GetSystemMetrics(SM_CYSCREEN);
#endif
        }
        else
        {
            DXRT_ASSERT(displayConfig["output_width"].IsInt(), "ERR. output_width must be integer");
            dst->board_width = displayConfig["output_width"].GetInt();

            DXRT_ASSERT(displayConfig.HasMember("output_height"), "ERR. output_height argument not placed");
            DXRT_ASSERT(displayConfig["output_height"].IsInt(), "ERR. output_height must be integer");
            dst->board_height = displayConfig["output_height"].GetInt();
        }
        if(displayConfig.HasMember("capture_period"))
        {
            DXRT_ASSERT(displayConfig["capture_period"].IsInt(), "ERR. capture_period must be integer");
            dst->input_capture_period_ms = displayConfig["capture_period"].GetInt();    
        }
        else
        {
            dst->input_capture_period_ms = INPUT_CAPTURE_PERIOD_MS;
        }

        if(displayConfig.HasMember("show_fps"))
        {
            DXRT_ASSERT(displayConfig["show_fps"].IsBool(), "ERR. show_fps must be boolean");
            dst->is_show_fps = displayConfig["show_fps"].GetBool();    
        }
        else
        {
            dst->is_show_fps = true;
        }
        
        if(displayConfig.HasMember("fill_blank"))
        {
            DXRT_ASSERT(displayConfig["fill_blank"].IsBool(), "ERR. fill_blank must be boolean");
            dst->is_fill_blank = displayConfig["fill_blank"].GetBool();    
        }
        else
        {
            dst->is_fill_blank = true;
        }

        if(displayConfig.HasMember("expand_mode"))
        {
            DXRT_ASSERT(displayConfig["expand_mode"].IsBool(), "ERR. expand_mode must be boolean");
            dst->is_expand_mode = displayConfig["expand_mode"].GetBool();    
        }
        else
        {
            dst->is_expand_mode = false;
        }
        if(displayConfig.HasMember("dynamic_window_mode"))
        {
            DXRT_ASSERT(displayConfig["dynamic_window_mode"].IsBool(), "ERR. dynamic_window_mode must be boolean");
            dst->is_fullsize_mode = !displayConfig["dynamic_window_mode"].GetBool();
        }
        else
        {
            dst->is_fullsize_mode = true;
        }

        dst->grid_cols = 0;
        dst->grid_rows = 0;
        if(displayConfig.HasMember("grid_cols"))
        {
            DXRT_ASSERT(displayConfig["grid_cols"].IsInt(), "ERR. grid_cols must be integer");
            dst->grid_cols = displayConfig["grid_cols"].GetInt();
        }
        if(displayConfig.HasMember("grid_rows"))
        {
            DXRT_ASSERT(displayConfig["grid_rows"].IsInt(), "ERR. grid_rows must be integer");
            dst->grid_rows = displayConfig["grid_rows"].GetInt();
        }

        dst->num_devices = 1;
        if(doc.HasMember("num_devices"))
        {
            DXRT_ASSERT(doc["num_devices"].IsInt(), "ERR. num_devices must be integer");
            dst->num_devices = doc["num_devices"].GetInt();
        }

        dst->sidebar_font_scale = 1.0f;
        if(displayConfig.HasMember("sidebar_font_scale"))
        {
            DXRT_ASSERT(displayConfig["sidebar_font_scale"].IsNumber(), "ERR. sidebar_font_scale must be number");
            dst->sidebar_font_scale = (float)displayConfig["sidebar_font_scale"].GetDouble();
        }
        
        DXRT_ASSERT(doc.HasMember("video_sources"), "ERR. video_sources argument not placed");
        DXRT_ASSERT(doc["video_sources"].IsArray(), "ERR. video_sources must be array");
        const rapidjson::Value& videoSources = doc["video_sources"];
        for(rapidjson::SizeType i = 0; i < videoSources.Size(); i++){
            const rapidjson::Value& videoSource = videoSources[i];
            std::pair<std::string, std::string> videoSourceInfo(std::pair<std::string, std::string>(videoSource[0].GetString(), videoSource[1].GetString()));
#if __riscv
            if(std::string(videoSource[1].GetString()) == "isp"){
                dst->video_sources.clear();
                dst->pre_saved_frame_count.clear();
                dst->video_sources.emplace_back(videoSourceInfo);
                dst->pre_saved_frame_count.emplace_back(-1);
                return 1;
            }
#endif
            if(std::string(videoSource[1].GetString()) == "offline")
            {
                if(videoSource.Size() == 2)
                {
                    dst->pre_saved_frame_count.emplace_back(0);
                }
                else if(videoSource.Size() == 3)
                {
                    dst->pre_saved_frame_count.emplace_back(videoSource[2].GetInt());
                }
            }else{
                dst->pre_saved_frame_count.emplace_back(-1);
            }
            dst->video_sources.emplace_back(videoSourceInfo);
        }
    }else{
        return -1;
    }
    return 1;
}

YoloParam getYoloParameter(std::string model_name){
    if(model_name == "yolov5s_320")
        return yolov5s_320;
    else if(model_name == "yolov5s_512")
        return yolov5s_512;
    else if(model_name == "yolov5s_640")
        return yolov5s_640;
    else if(model_name == "yolox_s_512")
        return yolox_s_512;
    else if(model_name == "yolov7_640")
        return yolov7_640;
    else if(model_name == "yolov7_512")
        return yolov7_512;
    else if(model_name == "yolov8_640")
        return yolov8_640;
    else if(model_name == "yolov5s_face_640")
        return yolov5s_face_640;
    else if(model_name == "yolov3_512")
        return yolov3_512;
    else if(model_name == "yolov4_416")
        return yolov4_416;
    else if(model_name == "yolov9_640")
        return yolov9_640;
    else if(model_name == "yolov5s_512_ppu")
        return yolov5s_512_ppu;
    else if(model_name == "scrfd_face_640_ppu")
        return scrfd_face_640_ppu;
    return yolov5s_512;
}
YoloParam yoloParam;

// --- CPU 로드 측정 (Linux) ---
#ifdef __linux
static float getCpuLoad()
{
    static uint64_t lastIdle = 0, lastTotal = 0;
    std::ifstream stat("/proc/stat");
    if(!stat.is_open()) return 0.f;
    std::string cpu;
    uint64_t user, nice, system, idle, iowait = 0, irq = 0, softirq = 0;
    stat >> cpu >> user >> nice >> system >> idle >> iowait >> irq >> softirq;
    uint64_t total = user + nice + system + idle + iowait + irq + softirq;
    uint64_t deltaIdle  = idle  - lastIdle;
    uint64_t deltaTotal = total - lastTotal;
    lastIdle  = idle;
    lastTotal = total;
    if(deltaTotal == 0) return 0.f;
    return (1.0f - (float)deltaIdle / deltaTotal) * 100.f;
}
#else
static float getCpuLoad() { return 0.f; }
#endif

// --- EXIT 버튼 마우스 콜백 ---
static bool g_exitRequested = false;
static cv::Rect g_exitBtnRect;

// --- DEEPX 디바이스 표시명 목록 ---
// dxrt-cli -s 의 "Device N: <variant>" 정보를 기반으로 사용자 친화적인 이름을 만든다.
// 예) M.2 보드의 M1 칩 → "DX-M1", H1 보드 → "DX-H1 Quattro"
//     동일 이름의 디바이스가 여러 개면 "DX-M1 * 3" 형태로 묶어서 반환.
static std::vector<std::string> getDeepxDeviceNames(int numDevices)
{
    std::vector<std::string> order;
    std::map<std::string, int> counts;
    for(int i = 0; i < numDevices; i++) {
        std::string name;
        try {
            auto status = dxrt::DeviceStatus::GetCurrentStatus(i);
            std::string board = status.BoardTypeStr();
            std::string variant = status.DeviceVariantStr();
            if(board == "H1") name = "DX-H1 Quattro";
            else if(!variant.empty()) name = "DX-" + variant;
            else name = "DEEPX DEVICE";
        } catch(...) {
            name = "DEEPX DEVICE";
        }
        if(counts.find(name) == counts.end()) order.push_back(name);
        counts[name]++;
    }
    // H1 Quattro 보드는 1장 = 4개의 칩으로 카운트되므로 4로 나눈다.
    auto it = counts.find("DX-H1 Quattro");
    if(it != counts.end() && it->second >= 4) it->second /= 4;

    std::vector<std::string> result;
    for(const auto& n : order) {
        int c = counts[n];
        if(c <= 1) result.push_back(n);
        else result.push_back(n + " * " + std::to_string(c));
    }
    return result;
}

// --- NPU average temperature ---
static float getNpuAvgTemp(int numDevices)
{
    if(numDevices <= 0) return 0.f;
    int sum = 0, count = 0;
    for(int i = 0; i < numDevices; i++) {
        try {
            auto status = dxrt::DeviceStatus::GetCurrentStatus(i);
            int temp = status.Temperature(0);
            if(temp > 0) { sum += temp; count++; }
        } catch(...) {}
    }
    return (count > 0) ? (float)sum / count : 0.f;
}

static void onMouseCallback(int event, int x, int y, int /*flags*/, void* /*userdata*/)
{
    if(event == cv::EVENT_LBUTTONDOWN)
    {
        if(g_exitBtnRect.contains(cv::Point(x, y)))
            g_exitRequested = true;
    }
}

// --- FreeType font instance (loaded once) ---
#ifdef HAVE_OPENCV_FREETYPE
static cv::Ptr<cv::freetype::FreeType2> g_ft2;
static bool g_ft2_initialized = false;

static cv::Ptr<cv::freetype::FreeType2> getFreeType()
{
    if(!g_ft2_initialized)
    {
        g_ft2_initialized = true;
        const char* fontPaths[] = {
            "/usr/share/fonts/truetype/ubuntu/Ubuntu-B.ttf",
            "/usr/share/fonts/truetype/ubuntu/Ubuntu-R.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
            nullptr
        };
        for(int i = 0; fontPaths[i]; i++)
        {
            try {
                g_ft2 = cv::freetype::createFreeType2();
                g_ft2->loadFontData(fontPaths[i], 0);
                std::cout << "[Sidebar] Loaded font: " << fontPaths[i] << std::endl;
                break;
            } catch(...) {
                g_ft2.release();
            }
        }
    }
    return g_ft2;
}
#endif

// --- Sidebar background image (loaded once) ---
static cv::Mat g_sidebarBg;
static bool g_sidebarBg_loaded = false;
static int g_sidebarBg_w = 0, g_sidebarBg_h = 0;

static const cv::Mat& getSidebarBg(int w, int h)
{
    if(!g_sidebarBg_loaded) {
        g_sidebarBg_loaded = true;
        cv::Mat raw = cv::imread("sample/dx_panel_logo.png", cv::IMREAD_UNCHANGED);
        if(raw.empty())
            raw = cv::imread("../sample/dx_panel_logo.png", cv::IMREAD_UNCHANGED);
        if(!raw.empty()) {
            // Convert RGBA to BGR (drop alpha, blend onto dark background)
            if(raw.channels() == 4) {
                cv::Mat bgr, alpha;
                std::vector<cv::Mat> ch;
                cv::split(raw, ch);
                cv::merge(std::vector<cv::Mat>{ch[0], ch[1], ch[2]}, bgr);
                alpha = ch[3];
                // Blend with dark background (15,15,15)
                cv::Mat bg(raw.rows, raw.cols, CV_8UC3, cv::Scalar(15, 15, 15));
                cv::Mat alphaF;
                alpha.convertTo(alphaF, CV_32F, 1.0/255.0);
                std::vector<cv::Mat> alphaChannels = {alphaF, alphaF, alphaF};
                cv::Mat alpha3;
                cv::merge(alphaChannels, alpha3);
                cv::Mat fgF, bgF;
                bgr.convertTo(fgF, CV_32FC3);
                bg.convertTo(bgF, CV_32FC3);
                cv::Mat blended;
                cv::multiply(fgF, alpha3, fgF);
                cv::multiply(bgF, cv::Scalar(1,1,1) - alpha3, bgF);
                cv::add(fgF, bgF, blended);
                blended.convertTo(g_sidebarBg, CV_8UC3);
                // Darken the result
                g_sidebarBg.convertTo(g_sidebarBg, -1, 0.7, 0);
            } else {
                g_sidebarBg = raw;
            }
            // std::cout << "[Sidebar] Loaded background: dx_panel_logo.png" << std::endl;
        }
    }
    // Resize cache if dimensions changed
    static cv::Mat resized;
    if(!g_sidebarBg.empty() && (w != g_sidebarBg_w || h != g_sidebarBg_h)) {
        cv::resize(g_sidebarBg, resized, cv::Size(w, h), 0, 0, cv::INTER_AREA);
        g_sidebarBg_w = w;
        g_sidebarBg_h = h;
    }
    return resized;
}

// --- 사이드바 렌더링 ---
static void renderSidebar(cv::Mat& frame,
                          int sidebarX, int sidebarW, int boardH,
                          int activeStreams, int numDevices,
                          float totalFps, bool calcFps,
                          const std::string& modelName,
                          float cpuLoad,
                          bool showSysStats,
                          float fontScale = 1.0f)
{
    // 배경: background image or solid color
    const cv::Mat& bgImg = getSidebarBg(sidebarW, boardH);
    if(!bgImg.empty()) {
        cv::Rect roi(sidebarX, 0, sidebarW, boardH);
        bgImg.copyTo(frame(roi));
    } else {
        cv::rectangle(frame,
                      cv::Point(sidebarX, 0), cv::Point(sidebarX + sidebarW, boardH),
                      cv::Scalar(15, 15, 15), cv::FILLED);
    }

    int x  = sidebarX + 8;
    int y  = 15;
    int fw = sidebarW - 16;  // 사용 가능한 폭

    // Skip rendering if sidebar is too small
    if(fw <= 0 || boardH < 200) return;

    // Get FreeType instance (falls back to cv::putText if unavailable)
#ifdef HAVE_OPENCV_FREETYPE
    auto ft2 = getFreeType();
    bool useFreeType = !ft2.empty();
#else
    bool useFreeType = false;
#endif

    // --- Resolution-proportional font heights (pixels), scaled by fontScale ---
    float fs = std::max(0.3f, fontScale);  // clamp minimum
    int labelFontH   = (int)(boardH * 0.013 * fs);
    int valueFontH   = (int)(boardH * 0.021 * fs);
    int titleFontH   = (int)(boardH * 0.016 * fs);
    int exitFontH    = (int)(boardH * 0.018 * fs);
    int taglineFontH = (int)(boardH * 0.010 * fs);

    int labelStep = (int)(boardH * 0.034 * fs);
    int valueStep = (int)(boardH * 0.048 * fs);
    int sectionGap = (int)(boardH * 0.028 * fs);

    int lineThick = std::max(1, (int)(boardH * 0.0010));

    // Helper: get text size using FreeType or fallback to Hershey
    auto ftGetSize = [&](const std::string& text, int fontH) -> cv::Size {
#ifdef HAVE_OPENCV_FREETYPE
        if(useFreeType) {
            int bl = 0;
            return ft2->getTextSize(text, fontH, -1, &bl);
        }
#endif
        int bl = 0;
        double scale = fontH / 22.0;
        return cv::getTextSize(text, cv::FONT_HERSHEY_SIMPLEX, scale, 1, &bl);
    };

    auto ftPutText = [&](const std::string& text, cv::Point org, int fontH, cv::Scalar color, int thick = -1) {
#ifdef HAVE_OPENCV_FREETYPE
        if(useFreeType) {
            ft2->putText(frame, text, org, fontH, color, thick, cv::LINE_AA, true);
            return;
        }
#endif
        double scale = fontH / 22.0;
        cv::putText(frame, text, org, cv::FONT_HERSHEY_SIMPLEX, scale, color, std::max(1, (int)(scale * 2)), cv::LINE_AA);
    };

    // EXIT button (small, top-right corner)
    int exitBtnW = (int)(fw * 0.35);
    int exitBtnH = (int)(boardH * 0.020);
    int exitBtnX = x + fw - exitBtnW;
    int exitBtnY = 5;
    g_exitBtnRect = cv::Rect(exitBtnX, exitBtnY, exitBtnW, exitBtnH);
    cv::rectangle(frame, g_exitBtnRect, cv::Scalar(40, 40, 180), cv::FILLED);
    {
        int eFontH = (int)(exitFontH * 0.65);
        auto tsz = ftGetSize("EXIT", eFontH);
        ftPutText("EXIT",
                  cv::Point(exitBtnX + (exitBtnW - tsz.width) / 2, exitBtnY + (exitBtnH + tsz.height) / 2),
                  eFontH, cv::Scalar(255, 255, 255));
    }
    y = exitBtnY + exitBtnH + (int)(boardH * 0.010);

    // Tagline
    {
        auto sz1 = ftGetSize("Edge AI for", taglineFontH);
        ftPutText("Edge AI for",
                  cv::Point(x + (fw - sz1.width) / 2, y + sz1.height),
                  taglineFontH, cv::Scalar(60, 60, 60));
        y += sz1.height + (int)(boardH * 0.004);
        int tagline2H = (int)(taglineFontH * 0.85);
        auto sz2 = ftGetSize("Everyone & Everywhere", tagline2H);
        ftPutText("Everyone & Everywhere",
                  cv::Point(x + (fw - sz2.width) / 2, y + sz2.height),
                  tagline2H, cv::Scalar(60, 60, 60));
        y += sz2.height + (int)(boardH * 0.010);
    }

    // Separator
    cv::line(frame, cv::Point(x, y), cv::Point(x + fw, y), cv::Scalar(50, 50, 50), lineThick);
    y += sectionGap;

    // "LIVE STATUS" title
    {
        auto tsz = ftGetSize("LIVE STATUS", titleFontH);
        ftPutText("LIVE STATUS",
                  cv::Point(x + (fw - tsz.width) / 2, y + tsz.height),
                  titleFontH, cv::Scalar(255, 180, 50));
        y += tsz.height + (int)(boardH * 0.010);
    }

    cv::line(frame, cv::Point(x, y), cv::Point(x + fw, y), cv::Scalar(50, 50, 50), lineThick);
    y += sectionGap;

    // Helper: shrink font height if text exceeds available width
    auto fitFontH = [&](const std::string& text, int fontH) -> int {
        auto sz = ftGetSize(text, fontH);
        if(sz.width > fw && sz.width > 0)
            return std::max(8, fontH * fw / sz.width);
        return fontH;
    };

    // Stats item render lambda
    auto drawStat = [&](const std::string& label, const std::string& value)
    {
        int lh = fitFontH(label, labelFontH);
        auto lsz = ftGetSize(label, lh);
        ftPutText(label,
                  cv::Point(x + (fw - lsz.width) / 2, y + lsz.height),
                  lh, cv::Scalar(130, 130, 130));
        y += labelStep;

        int vh = fitFontH(value, valueFontH);
        auto vsz = ftGetSize(value, vh);
        ftPutText(value,
                  cv::Point(x + (fw - vsz.width) / 2, y + vsz.height),
                  vh, cv::Scalar(220, 220, 220));
        y += valueStep;
    };

    char buf[64];
    drawStat("ACTIVE STREAMS", std::to_string(activeStreams));

    // DEEPX DEVICES: numDevices 개수 대신 디바이스 종류명(DX-M1, DX-H1 Quattro 등)을 표시
    {
        auto deviceNames = getDeepxDeviceNames(numDevices);
        if(deviceNames.empty()) deviceNames.push_back(std::to_string(numDevices));

        int lh = fitFontH("DEEPX DEVICES", labelFontH);
        auto lsz = ftGetSize("DEEPX DEVICES", lh);
        ftPutText("DEEPX DEVICES",
                  cv::Point(x + (fw - lsz.width) / 2, y + lsz.height),
                  lh, cv::Scalar(130, 130, 130));
        y += labelStep;

        int devFontH = (deviceNames.size() > 1) ? (int)(valueFontH * 0.78) : valueFontH;
        int devStep  = (deviceNames.size() > 1) ? (int)(valueStep * 0.78) : valueStep;
        for(size_t k = 0; k < deviceNames.size(); k++) {
            int vh = fitFontH(deviceNames[k], devFontH);
            auto vsz = ftGetSize(deviceNames[k], vh);
            ftPutText(deviceNames[k],
                      cv::Point(x + (fw - vsz.width) / 2, y + vsz.height),
                      vh, cv::Scalar(220, 220, 220));
            y += (k + 1 == deviceNames.size()) ? valueStep : devStep;
        }
    }

    if(calcFps)
    {
        snprintf(buf, sizeof(buf), "%.1f", totalFps);
        drawStat("TOTAL FPS", buf);
        float avg = (activeStreams > 0) ? totalFps / activeStreams : 0.f;
        snprintf(buf, sizeof(buf), "%.1f", avg);
        drawStat("AVG FPS/STREAM", buf);
    }
    else
    {
        drawStat("TOTAL FPS",     "-");
        drawStat("AVG FPS/STREAM", "-");
    }

    // Format model name: remove numeric-only segments (resolution), uppercase
    // e.g. "yolov5s_512_ppu" -> "YOLOV5S PPU", "yolov8_640" -> "YOLOV8"
    std::string displayModel;
    {
        std::string tmp = modelName;
        // Split by '_', keep only non-pure-numeric segments
        std::string seg;
        for(size_t i = 0; i <= tmp.size(); i++) {
            if(i == tmp.size() || tmp[i] == '_') {
                if(!seg.empty()) {
                    bool allDigit = true;
                    for(char c : seg) { if(!std::isdigit(c)) { allDigit = false; break; } }
                    if(!allDigit) {
                        if(!displayModel.empty()) displayModel += ' ';
                        displayModel += seg;
                    }
                }
                seg.clear();
            } else {
                seg += std::toupper(tmp[i]);
            }
        }
    }
    // MODEL - value uses smaller font since model names can be long
    {
        int lh = fitFontH("MODEL", labelFontH);
        auto lsz = ftGetSize("MODEL", lh);
        ftPutText("MODEL",
                  cv::Point(x + (fw - lsz.width) / 2, y + lsz.height),
                  lh, cv::Scalar(130, 130, 130));
        y += labelStep;

        int modelFontH = (int)(valueFontH * 0.7);
        int mh = fitFontH(displayModel, modelFontH);
        auto msz = ftGetSize(displayModel, mh);
        ftPutText(displayModel,
                  cv::Point(x + (fw - msz.width) / 2, y + msz.height),
                  mh, cv::Scalar(220, 220, 220));
        y += valueStep;
    }

    if(showSysStats)
    {
        snprintf(buf, sizeof(buf), "%.1f%%", cpuLoad);
        drawStat("CPU LOAD", buf);

        float npuTemp = getNpuAvgTemp(numDevices);
        if(npuTemp > 0.f) {
            if(useFreeType)
                snprintf(buf, sizeof(buf), "%.0f\xC2\xB0""C", npuTemp);  // UTF-8 degree sign
            else
                snprintf(buf, sizeof(buf), "%.0f'C", npuTemp);
            drawStat("NPU TEMP", buf);
        }
    }
}

static int devideBoard(int numImages)
{
    return (int)ceil(sqrt(numImages));
}

// --- 상단 타이틀 바 ---
// 좌측: 빨간 다각형 + "<N>ch Real-time Processing" (채널 수 강조)
// 우측: 다크 다각형 + "YOLO Object Detection on <DEVICE> · Single-Chip Multi-Stream AI"
// 좌/우 경계는 "/" 모양 사선으로 맞물림.
static void renderTitleBar(cv::Mat& frame, int x, int width, int height,
                           int numChannels, int numDevices)
{
    if(width <= 0 || height <= 0) return;

    // 색상 (BGR)
    const cv::Scalar COLOR_RED   (40,  40, 210);   // 좌측 강조 박스
    const cv::Scalar COLOR_DARK  (22,  22,  22);   // 우측 어두운 박스
    const cv::Scalar COLOR_ACCENT(40,  40, 210);   // 좌/우 사이 스트라이프
    const cv::Scalar COLOR_TEXT  (245, 245, 245);
    const cv::Scalar COLOR_SUB   (170, 170, 170);

    // 좌측 빨간 다각형 폭 (그리드 폭의 40%, 슬래시 가운데 기준)
    int leftW = std::max(1, (int)(width * 0.40));
    // 빨강과 다크 사이를 가르는 슬래시(/)의 기울기
    int slant = std::max(6, (int)(height * 0.7));

    // 좌측 빨간 다각형: 우측 가장자리가 "/" 모양으로 기울어진 사각형
    //   top-right 는 bottom-right 보다 우측으로 slant 만큼 이동
    int bx = x + leftW - slant / 2;  // 슬래시 가운데가 leftW 위치에 오도록 조정
    std::vector<cv::Point> leftPoly = {
        {x,            0},
        {bx + slant,   0},
        {bx,           height},
        {x,            height}
    };
    cv::fillPoly(frame, std::vector<std::vector<cv::Point>>{leftPoly}, COLOR_RED, cv::LINE_AA);

    // 우측 다크 다각형: 좌측 가장자리가 빨간 다각형과 맞물리도록 "/" 기울기
    std::vector<cv::Point> rightPoly = {
        {bx + slant,   0},
        {x + width,    0},
        {x + width,    height},
        {bx,           height}
    };
    cv::fillPoly(frame, std::vector<std::vector<cv::Point>>{rightPoly}, COLOR_DARK, cv::LINE_AA);

    // 텍스트 배치를 위한 사각형 영역 (다각형의 안전 구역)
    cv::Rect leftRect (x,               0, bx - x,                    height);  // 좌측 빨강 안전영역
    int rightTextX    = bx + slant;
    cv::Rect rightRect(rightTextX,      0, x + width - rightTextX,    height);  // 우측 다크 안전영역

    // --- 텍스트 ---
    std::string leftText  = std::to_string(numChannels) + "ch Real-time Processing";
    std::string rightText = "YOLO Object Detection - DEEPX NPU Inference";

    int leftFontH  = std::max(12, (int)(height * 0.38));
    int rightFontH = leftFontH;

    auto drawText = [&](const std::string& text, const cv::Rect& box,
                        int fontH, cv::Scalar color, bool bold) {
#ifdef HAVE_OPENCV_FREETYPE
        auto ft2 = getFreeType();
        if(!ft2.empty()) {
            int bl = 0;
            cv::Size tsz = ft2->getTextSize(text, fontH, -1, &bl);
            int avail = box.width - 16;
            if(tsz.width > avail && tsz.width > 0)
                fontH = std::max(10, fontH * avail / tsz.width);
            tsz = ft2->getTextSize(text, fontH, -1, &bl);
            cv::Point org(box.x + (box.width  - tsz.width)  / 2,
                          box.y + (box.height + tsz.height) / 2 - 2);
            ft2->putText(frame, text, org, fontH, color, -1, cv::LINE_AA, true);
            return;
        }
#endif
        double scale = fontH / 22.0;
        int thick = std::max(1, (int)(scale * (bold ? 2.4 : 1.8)));
        int bl = 0;
        cv::Size tsz = cv::getTextSize(text, cv::FONT_HERSHEY_SIMPLEX, scale, thick, &bl);
        int avail = box.width - 16;
        if(tsz.width > avail && tsz.width > 0) {
            scale = scale * avail / tsz.width;
            tsz = cv::getTextSize(text, cv::FONT_HERSHEY_SIMPLEX, scale, thick, &bl);
        }
        cv::Point org(box.x + (box.width  - tsz.width)  / 2,
                      box.y + (box.height + tsz.height) / 2);
        cv::putText(frame, text, org, cv::FONT_HERSHEY_SIMPLEX, scale,
                    color, thick, cv::LINE_AA);
    };

    drawText(leftText,  leftRect,  leftFontH,  COLOR_TEXT, true);
    drawText(rightText, rightRect, rightFontH, COLOR_TEXT, true);

    // 하단 1px 라이트 라인으로 그리드와 자연스럽게 구분
    cv::line(frame, cv::Point(x, height - 1),
             cv::Point(x + width - 1, height - 1),
             cv::Scalar(60, 60, 60), 1);
}

int main(int argc, char *argv[])
{
DXRT_TRY_CATCH_BEGIN
    std::string configPath = "";
    double frameCount = 0.0, window_size = 60.0;
    bool loggingVersion = false;

    AppConfig appConfig;

    cxxopts::Options options("yolo_multi", "yolo multi channels application usage ");
    options.add_options()
        ("c, config", "(* required) use config json file for run application", cxxopts::value<std::string>(configPath))
        ("t, test", "test mode", cxxopts::value<bool>(loggingVersion)->default_value("false"))
        ("window_size", "FPS by average over the last {window_size} seconds (default: 60)", cxxopts::value<double>(window_size)->default_value("60"))
        ("h, help", "print usage")
    ;
    auto cmd = options.parse(argc, argv);
    if(cmd.count("help"))
    {
        std::cout << options.help() << std::endl;
        exit(0);
    }
    if(configPath.empty())
    {
        std::cout << "error: no config json file arguments." << std::endl;
        std::cout << "Use -h or --help for usage information." << std::endl;
        exit(0);
    }

    if(ApplicationJsonParser(configPath, &appConfig) < 0)
    {
        std::cout << "error: failed to parse config json file." << std::endl;
        std::cout << "Use -h or --help for usage information." << std::endl;
        exit(0);
    }

    LOG_VALUE(configPath);

    const int BOARD_WIDTH = appConfig.board_width;
    const int BOARD_HEIGHT = appConfig.board_height;

    // 상단 타이틀 바 높이 (몇 채널 라이브 데모인지 표시)
    const int TITLE_HEIGHT = std::max(24, (int)(BOARD_HEIGHT * 0.04));

    // 사이드바 레이아웃 (is_show_fps가 true면 우측 15% 사이드바 사용)
    const int SIDEBAR_WIDTH = appConfig.is_show_fps ? (int)(BOARD_WIDTH * 0.12) : 0;
    const int GRID_WIDTH = BOARD_WIDTH - SIDEBAR_WIDTH;

    // 그리드 크기 결정: JSON에 명시되면 사용, 아니면 자동(sqrt)
    int grid_cols, grid_rows;
    if(appConfig.grid_cols > 0 && appConfig.grid_rows > 0)
    {
        grid_cols = appConfig.grid_cols;
        grid_rows = appConfig.grid_rows;
    }
    else
    {
        int n = (int)appConfig.video_sources.size();
        grid_cols = (int)ceil(sqrt((double)n));
        grid_rows = (grid_cols > 0) ? (int)ceil((double)n / grid_cols) : 1;
    }
    int divWidth  = GRID_WIDTH  / grid_cols;
    int divHeight = (BOARD_HEIGHT - TITLE_HEIGHT) / grid_rows;
    if(appConfig.is_expand_mode && appConfig.video_sources.size()!=33 && appConfig.video_sources.size()!=73 && appConfig.video_sources.size()!= 61 && appConfig.video_sources.size()!=41) {
        appConfig.is_expand_mode = false;
    }

    // 스트림 셀 간 구분선 두께(px). 각 셀을 GAP만큼 줄이고 GAP/2 만큼 이동시켜
    // 인접 셀 사이가 회색 배경(아래 outFrame 초기색)으로 노출되도록 함.
    // 매 프레임 그리지 않으므로 런타임 비용 0.
    const int SEPARATOR_GAP = std::max(2, BOARD_HEIGHT / 360);
    const int CELL_OFFSET   = SEPARATOR_GAP / 2;
    const cv::Scalar SEPARATOR_COLOR(0, 0, 0);

    cv::Mat outFrame = cv::Mat(cv::Size(BOARD_WIDTH, BOARD_HEIGHT), CV_8UC3, SEPARATOR_COLOR);
    // 사이드바 영역은 사이드바 자체가 매 프레임 채우므로 그대로 둠.
    auto io = dxrt::InferenceOption();
    io.useORT = false;
    auto ie = std::make_shared<dxrt::InferenceEngine>(appConfig.model_path, io);
    if(!(dxdemo::common::minversionforRTandCompiler(ie.get()) || ie.get()->IsPPU()))
    {
        std::cerr << "[DXDEMO] [ER] The version of the compiled model is not compatible with the version of the runtime. Please compile the model again." << std::endl;
        return -1;
    }
    yoloParam = getYoloParameter(appConfig.model_name);
    Yolo yolo = Yolo(yoloParam);
    auto& profiler = dxrt::Profiler::GetInstance();
    std::vector<std::shared_ptr<ObjectDetection>> apps;
    uint64_t allFrameCount = 0;  // 64비트로 변경하여 오버플로우 방지
    bool calcFps = false;

    // ---- 카메라 강조 레이아웃 (is_expand_mode와 별개) ----
    // "camera" 입력이 있으면 그 중 첫 번째를 가운데 영역에 확장 배치하고
    // 노란 테두리 + LIVE 배지를 표시. 모든 카메라 입력에는 노란 테두리/LIVE 적용.
    const int CAMERA_BORDER       = std::max(4, BOARD_HEIGHT / 240);  // 노란 테두리 두께
    const cv::Scalar CAMERA_COLOR(0, 255, 255);                        // BGR Yellow

    int cameraExpandIdx = -1;
    int cameraScale = 1;
    int cameraOriginCol = 0, cameraOriginRow = 0;
    std::vector<bool> cameraReservedCell(grid_cols * grid_rows, false);
    if(!appConfig.is_expand_mode)
    {
        for(int i = 0; i < (int)appConfig.video_sources.size(); i++)
        {
            const std::string& srcType = appConfig.video_sources[i].second;
            if(srcType == "camera"
               || srcType == "camera_image"
               || srcType == "camera_video")
            {
                cameraExpandIdx = i;
                break;
            }
        }
        if(cameraExpandIdx >= 0)
        {
            // 카메라 셀이 전체 그리드 면적의 20% 를 넘지 않도록 결정
            //   scale ≤ floor( sqrt(0.20 × cols × rows) )
            // 예) 5x5→2(16%), 8x8→3(14%), 10x10→4(16%), 16x16→7(19%),
            //     30x30→13(18%), 100x100→44(19%), 4x4→1(확장 없음)
            cameraScale = (int)std::floor(std::sqrt(0.20 * (double)grid_cols * grid_rows));
            if(cameraScale < 1) cameraScale = 1;

            int totalCells   = grid_cols * grid_rows;
            int othersCount  = (int)appConfig.video_sources.size() - 1;
            // 다른 스트림이 들어갈 셀이 부족하면 점진적으로 축소
            while(cameraScale > 1
                  && othersCount + cameraScale * cameraScale > totalCells)
            {
                cameraScale--;
            }

            cameraOriginCol = (grid_cols - cameraScale) / 2;
            cameraOriginRow = (grid_rows - cameraScale) / 2;
            for(int r = 0; r < cameraScale; r++)
                for(int c = 0; c < cameraScale; c++)
                    cameraReservedCell[(cameraOriginRow + r) * grid_cols
                                        + (cameraOriginCol + c)] = true;
        }
    }
    
    if(appConfig.is_expand_mode)
    {
	    int position_index=0;
        int Window_scale = 2;
        if(appConfig.video_sources.size() == 41 || appConfig.video_sources.size() == 73){
            Window_scale = 3;
        }
        for(int i=0;i<(int)appConfig.video_sources.size(); i++)
        {
		if(appConfig.video_sources.size() == 33){
            if(i < 14){
				position_index = i;
			} else if(i < 18){
				position_index = i+2;
			} else if (i < 32) {
				position_index = i+4;
			} else {
				position_index = 14;
			}
        }else if(appConfig.video_sources.size() == 41){
            if(i < 16){
				position_index = i;
			} else if(i < 20){
				position_index = i+3;
			} else if (i < 24) {
				position_index = i+6;
			} else if (i < 40) {
				position_index = i+9;
			} else {
				position_index = 16;
			}
        }else if(appConfig.video_sources.size() == 73){
            if(i < 30){
				position_index = i;
			} else if(i < 36){
				position_index = i+3;
			} else if (i < 42) {
				position_index = i+6;
			} else if (i < 72) {
				position_index = i+9;
			} else {
				position_index = 30;
			}
        }else if(appConfig.video_sources.size() == 61){
		    if(i < 27){
                position_index = i;
            } else if(i < 33){
                    position_index = i+2;
            } else if (i < 60) {
                    position_index = i+4;
            } else {
                    position_index = 27;
            }
	}
            
	   if( i == (int)appConfig.video_sources.size() - 1){ 
                apps.emplace_back(
                    std::make_shared<ObjectDetection>(
                        ie, appConfig.video_sources[i], i, yoloParam.width, yoloParam.height,
                        divWidth*Window_scale - SEPARATOR_GAP, divHeight*Window_scale - SEPARATOR_GAP,
                        divWidth*(position_index%grid_cols) + CELL_OFFSET,
                        TITLE_HEIGHT + divHeight*(position_index/grid_cols) + CELL_OFFSET,
                        appConfig.pre_saved_frame_count[i]
                    ) 
                );
	   } else {
                apps.emplace_back(
                    std::make_shared<ObjectDetection>(
                        ie, appConfig.video_sources[i], i, yoloParam.width, yoloParam.height,
                        divWidth - SEPARATOR_GAP, divHeight - SEPARATOR_GAP,
                        divWidth*(position_index%grid_cols) + CELL_OFFSET,
                        TITLE_HEIGHT + divHeight*(position_index/grid_cols) + CELL_OFFSET,
                        appConfig.pre_saved_frame_count[i]
                    ) 
                );
	    }

            std::cout << *apps.back() << std::endl;
        }
    }else
    {
        // 일반 레이아웃 (카메라 강조 포함)
        auto cellRectFor = [&](int gridIdx, bool isCameraExpanded) {
            int cols = isCameraExpanded ? cameraScale : 1;
            int rows = isCameraExpanded ? cameraScale : 1;
            int col  = isCameraExpanded ? cameraOriginCol : (gridIdx % grid_cols);
            int row  = isCameraExpanded ? cameraOriginRow : (gridIdx / grid_cols);
            cv::Rect r;
            r.x = divWidth  * col + CELL_OFFSET;
            r.y = TITLE_HEIGHT + divHeight * row + CELL_OFFSET;
            r.width  = divWidth  * cols - SEPARATOR_GAP;
            r.height = divHeight * rows - SEPARATOR_GAP;
            return r;
        };

        // 일반 입력에 사용할 다음 빈 셀 인덱스
        int nextCellIdx = 0;
        auto advanceToFreeCell = [&]() {
            while(nextCellIdx < grid_cols * grid_rows
                  && cameraReservedCell[nextCellIdx])
                nextCellIdx++;
        };

        for(int i = 0; i < (int)appConfig.video_sources.size(); i++)
        {
            const std::string& srcType  = appConfig.video_sources[i].second;
            const bool isCamera         = (srcType == "camera"
                                           || srcType == "camera_image"
                                           || srcType == "camera_video");
            const bool isCameraExpanded = (i == cameraExpandIdx);

            cv::Rect cell;
            if(isCameraExpanded)
            {
                cell = cellRectFor(0, true);
            }
            else
            {
                advanceToFreeCell();
                if(nextCellIdx >= grid_cols * grid_rows) break;
                cell = cellRectFor(nextCellIdx, false);
                nextCellIdx++;
            }

            // 카메라 입력은 노란 테두리 폭만큼 안쪽으로 더 inset
            int border = isCamera ? CAMERA_BORDER : 0;
            int destW = std::max(1, cell.width  - 2 * border);
            int destH = std::max(1, cell.height - 2 * border);
            int posX  = cell.x + border;
            int posY  = cell.y + border;

            // 노란 테두리: outFrame 위에 셀 영역 전체를 노랑으로 1회 채움
            // (스트림 ROI는 안쪽에 copy 되므로 가장자리만 노랑이 남음)
            if(isCamera)
            {
                cv::rectangle(outFrame, cell, CAMERA_COLOR, cv::FILLED);
            }

            apps.emplace_back(
                std::make_shared<ObjectDetection>(
                    ie, appConfig.video_sources[i], i, yoloParam.width, yoloParam.height,
                    destW, destH, posX, posY,
                    appConfig.pre_saved_frame_count[i]
                ) 
            );
            if(isCamera) apps.back()->SetLive(true);
            std::cout << *apps.back() << std::endl;
        }
        if(appConfig.is_fill_blank && !appConfig.is_expand_mode)
        {
            for(int i = (int)appConfig.video_sources.size();
                i < grid_cols * grid_rows; i++)
            {
                advanceToFreeCell();
                if(nextCellIdx >= grid_cols * grid_rows) break;
                cv::Rect cell = cellRectFor(nextCellIdx, false);
                nextCellIdx++;
                apps.emplace_back(
                    std::make_shared<ObjectDetection>(
                        ie, i,
                        cell.width, cell.height,
                        cell.x, cell.y
                    )
                );
            }
        }
    }
    

    std::function<int(std::vector<std::shared_ptr<dxrt::Tensor>>, void*)> postProcCallBack = \
        [&](std::vector<std::shared_ptr<dxrt::Tensor>> outputs, void* arg)
        {
            ObjectDetection *app = (ObjectDetection *)arg;
            app->PostProc(outputs);
            return 0;
        };
    ie->RegisterCallback(postProcCallBack);

#if !__riscv
    cv::namedWindow(DISPLAY_WINDOW_NAME, cv::WINDOW_NORMAL);
    if(appConfig.is_fullsize_mode)
    {
        cv::setWindowProperty(DISPLAY_WINDOW_NAME, cv::WND_PROP_FULLSCREEN, cv::WINDOW_FULLSCREEN);
    }
    else
    {
        cv::resizeWindow(DISPLAY_WINDOW_NAME, BOARD_WIDTH, BOARD_HEIGHT);
    }
    cv::moveWindow(DISPLAY_WINDOW_NAME, 0, 0);
    cv::setMouseCallback(DISPLAY_WINDOW_NAME, onMouseCallback, nullptr);
#endif

    for(auto &app:apps)
    {
        app->Run(appConfig.input_capture_period_ms);
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    profiler.Add("spread");
    /* Debugging */
    std::vector<cv::Rect> dstPoint = std::vector<cv::Rect>(apps.size(), cv::Rect(0, 0, 0, 0));
    for(int i = 0; i < (int)apps.size(); i++)
    {
        dstPoint[i].x = apps[i]->Position().first;
        dstPoint[i].y = apps[i]->Position().second;
        dstPoint[i].width = apps[i]->Resolution().first;
        dstPoint[i].height = apps[i]->Resolution().second;
    }
    dxdemo::common::StatusLog sl;
    sl.period = 500, sl.threadStatus.store(0);
    std::thread log_thread = std::thread(&dxdemo::common::logThreadFunction, &sl);
    auto start = std::chrono::high_resolution_clock::now();
    long long duration = 0;
    long long passTime = 0;
    std::deque<std::pair<std::chrono::time_point<std::chrono::high_resolution_clock>, uint64_t>> timestampedCounts;
    bool calcStarted = false;
    std::vector<uint64_t> lastProcessedCounts;

    // CPU/NPU 시스템 모니터 표시 토글 ('m' 키). 기본 off.
    bool showSysStats = false;

    while(true)
    {
        frameCount = 0.1;
        float resultFps = 0.f;
        
        for(int i = 0; i < (int)apps.size(); i++)
        {
            cv::Mat roi = outFrame(dstPoint[i]);
            apps[i]->ResultFrame().copyTo(roi);
        }

        allFrameCount++;

        if(calcFps)
        {
            uint64_t checkSum = 0;  // int에서 uint64_t로 변경하여 오버플로우 방지
            for(int i = 0; i < (int)appConfig.video_sources.size(); i++)
            {
                uint64_t currentCount = apps[i]->GetPostProcessCount();
                if(calcStarted && i < (int)lastProcessedCounts.size())
                {
                    // 이전 측정값과의 차이만 계산 (delta 방식)
                    uint64_t delta = (currentCount > lastProcessedCounts[i]) ? 
                                    (currentCount - lastProcessedCounts[i]) : 0;
                    // 오버플로우 체크 추가
                    if(checkSum > UINT64_MAX - delta) {
                        std::cerr << "Warning: checkSum overflow detected, resetting..." << std::endl;
                        checkSum = delta;  // 오버플로우 시 현재 delta만 사용
                    } else {
                        checkSum += delta;
                    }
                }
                // 현재 카운트를 저장 (다음 측정을 위해)
                if(i >= (int)lastProcessedCounts.size())
                    lastProcessedCounts.resize(i + 1);
                lastProcessedCounts[i] = currentCount;
            }
            
            // 현재 시간과 함께 프레임 카운트 저장
            auto now = std::chrono::high_resolution_clock::now();
            timestampedCounts.push_back({now, checkSum});
            
            // window_size 초보다 오래된 데이터 제거 (오버플로우 방지)
            if(window_size > 0 && window_size < LLONG_MAX / 1000) {
                auto cutoff = now - std::chrono::milliseconds(static_cast<long long>(window_size * 1000));
                while(!timestampedCounts.empty() && timestampedCounts.front().first < cutoff)
                {
                    timestampedCounts.pop_front();
                }
            }
        }


        auto end = std::chrono::high_resolution_clock::now();
        duration = std::chrono::duration_cast<std::chrono::milliseconds>(end-start).count();
        if(passTime != -1) passTime = duration;
        if(passTime > 1000 && calcFps == false)
        {
            calcFps = true;
            calcStarted = true;
            passTime = 0;
            start = std::chrono::high_resolution_clock::now();
            // 초기 카운트 값들을 저장
            lastProcessedCounts.resize(appConfig.video_sources.size());
            for(int i = 0; i < (int)appConfig.video_sources.size(); i++)
            {
                lastProcessedCounts[i] = apps[i]->GetPostProcessCount();
            }
        }

        // 프레임 카운트 집계
        frameCount = 0.0;
        for(const auto& entry : timestampedCounts)
        {
            frameCount += entry.second;
        }

        if(calcFps && calcStarted)
        {
            if(!timestampedCounts.empty())
            {
                if(timestampedCounts.size() > 1)
                {
                    // 첫 번째와 마지막 타임스탬프 간의 실제 시간 간격 계산
                    auto timeSpan = std::chrono::duration_cast<std::chrono::milliseconds>(
                        timestampedCounts.back().first - timestampedCounts.front().first).count();
                    
                    if(timeSpan > 0)
                    {
                        // 실제 시간 간격 기반으로 FPS 계산
                        resultFps = (frameCount * 1000.0) / timeSpan;
                    }
                    else
                    {
                        // 시간 간격이 0이면 현재 프레임 카운트만 사용
                        resultFps = frameCount;
                    }
                }
                else
                {
                    // 단일 샘플인 경우
                    resultFps = frameCount;
                }
            }
            else
            {
                resultFps = 0.0f;
            }
        }
        
        if(appConfig.is_show_fps)
        {
            float cpuLoad = getCpuLoad();
            renderSidebar(outFrame,
                          GRID_WIDTH, SIDEBAR_WIDTH, BOARD_HEIGHT,
                          (int)appConfig.video_sources.size(),
                          appConfig.num_devices,
                          resultFps, calcFps,
                          appConfig.model_name,
                          cpuLoad,
                          showSysStats,
                          appConfig.sidebar_font_scale);
        }
        renderTitleBar(outFrame, 0, GRID_WIDTH, TITLE_HEIGHT,
                       (int)appConfig.video_sources.size(),
                       appConfig.num_devices);
        sl.frameNumber = std::min(allFrameCount, (uint64_t)UINT_MAX);  // 오버플로우 방지
        sl.runningTime = duration;
        if (loggingVersion)
            sl.threadStatus.store(2);
        else
            sl.threadStatus.store(1);
        
        sl.statusCheckCV.notify_one();
        
#if __riscv
        std::cout << "press 'q' and enter to exit. " << std::endl;
        int key = getchar();
#else
        cv::imshow(DISPLAY_WINDOW_NAME, outFrame);

        int key = cv::waitKey(1);
#endif
        if(key == 0x1B || key == 0x71 || g_exitRequested) //'ESC' or 'q' or EXIT button
        {
            sl.threadStatus.store(-1);
            for(auto &app:apps)
            {
                app->Stop();
            }
            log_thread.join();
            break;
        }
        else if(key == 0x74) // 't'
        {
            for(auto &app:apps)
            {
                app->Toggle();
            }
        }
        else if(key == 0x6D) // 'm' : CPU LOAD / NPU TEMP 표시 토글
        {
            showSysStats = !showSysStats;
        }
        
    }
    profiler.Erase("spread");
#ifdef __linux__
    sleep(1);
#elif _WIN32
    Sleep(1000);
#endif
DXRT_TRY_CATCH_END    
    return 0;
}
