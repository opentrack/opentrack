#include "model_adapters.h"
#include "ftnoir_tracker_neuralnet.h"
#include "compat/macros.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numeric>

namespace neuralnet_tracker_tests
{

void assert_impl_(bool ok, [[maybe_unused]] const char* file, int line, const char* func, const char* condition_str)
{
    if (ok)
        return;
    std::cerr << "Failed tracker-neuralnet test, " << func << "L" << line << ", assert: " << condition_str << std::endl;
    std::exit(-1);
}

// Always active. Even in release builds.
#define assert_(condition) assert_impl_(condition, __FILE__, __LINE__, tr_function_name, #condition)



void test_find_input_intensity_quantile()
{
    cv::Mat data(10, 10, CV_8UC1);
    std::iota(data.begin<uint8_t>(), data.end<uint8_t>(), 0);

    const float pct = 90;

    const int val = neuralnet_tracker_ns::find_input_intensity_quantile(data, pct);

    assert_(val == int(10 * 10 * pct / 100.f));
}

void test_normalize_brightness()
{
    cv::Mat data(10, 10, CV_8UC1);
    std::iota(data.begin<uint8_t>(), data.end<uint8_t>(), 0);

    cv::Mat out;
    neuralnet_tracker_ns::normalize_brightness(data, out);

    auto [minit, maxit] = std::minmax_element(out.begin<float>(), out.end<float>());
    const auto minval = *minit;
    const auto maxval = *maxit;
    assert_(std::abs(minval + 0.5f) < 0.02);
    // If the brightest value is lower than half-max, it will be boosted to half-max.
    // Otherwise it will just be rescaled to [-.5, 0.5 ]. Here we have the low-brightness case.
    assert_(std::abs(maxval - 0.0f) < 0.02);
}

using neuralnet_tracker_ns::ImagePyramid;

static constexpr int BIG_PYRAMID_SIZE = 7680;
static constexpr int SMALL_PYRAMID_SIZE = 320;

cv::Mat make_image(int width)
{
    return cv::Mat((width*10)/16, width, CV_8UC3, cv::Scalar(42));
}

void test_image_pyramid()
{
    ImagePyramid pyramid;
    pyramid.init(make_image(BIG_PYRAMID_SIZE));
    {
        assert_(pyramid.max_levels == 4);
        assert_(pyramid.depth() == 4);
        assert_(pyramid.image().cols == BIG_PYRAMID_SIZE);
        assert_(pyramid.image(1).cols == BIG_PYRAMID_SIZE/2);
        assert_(pyramid.image(2).cols == BIG_PYRAMID_SIZE/4);
        assert_(pyramid.image(3).cols == BIG_PYRAMID_SIZE/8);
        assert_(pyramid.image(pyramid.depth()-1).cols == BIG_PYRAMID_SIZE/8);
        assert_(pyramid.image(pyramid.depth()-1).type() == CV_8UC3);
        assert_(*pyramid.image(pyramid.depth()-1).ptr() == 42);
        assert_(pyramid.greyscale().type() == CV_8UC1);
    }
    pyramid.init(make_image(SMALL_PYRAMID_SIZE));
    {
        assert_(pyramid.max_levels == 4);
        assert_(pyramid.depth() == 1);
        assert_(pyramid.image().cols == SMALL_PYRAMID_SIZE);
        assert_(pyramid.image(pyramid.depth()-1).cols == SMALL_PYRAMID_SIZE);
        assert_(pyramid.image(pyramid.depth()-1).type() == CV_8UC3);
        assert_(*pyramid.image(pyramid.depth()-1).ptr() == 42);
        assert_(pyramid.greyscale().type() == CV_8UC1);
    }
}


void test_crop()
{
    ImagePyramid pyramid;
    const float desired_roi_width = 100.;
    const std::vector<float> test_roi_widths = {
        10000., 800., 410., 380., 310., 290., 210., 190., 110., 90., 55., 45., 10., 1., 0.
    };

    pyramid.init(make_image(BIG_PYRAMID_SIZE));
    for (float test_width : test_roi_widths)
    {
        const cv::Rect2f full_res_roi = { 100.f, 100.f, test_width, test_width };
        auto crop = pyramid.crop(full_res_roi, int(desired_roi_width));
        // The returned image must be a view into the pyramid, no copy.
        // scale = full-res / level => level_index = log2(scale)
        const auto level = static_cast<int>(std::round(std::log2(crop.scale)));
        assert_(crop.image.data == pyramid.image(level).data);
        assert_(crop.greyscale.data == pyramid.greyscale(level).data);
        if (test_width >= desired_roi_width)
        {
            // The roi's resolution on the selected level must not be smaller than the desired one.
            assert_(crop.roi.width >= desired_roi_width);
        }
        else
        {
            // Nothing to downscale, the network has to upscale the crop.
        }
        // Mapping the roi back to full resolution must conserve its size (up to rounding
        // of the roi to integer level coordinates, which is at most half a level pixel).
        assert_(std::abs(crop.roi.width * crop.scale - test_width) <= crop.scale * 0.5f + 1e-3f);
    }

    pyramid.init(make_image(SMALL_PYRAMID_SIZE));
    for (float test_width : test_roi_widths)
    {
        const cv::Rect2f full_res_roi = { 0.f, 0.f, test_width, test_width };
        auto crop = pyramid.crop(full_res_roi, int(desired_roi_width));
        assert_(crop.scale == 1.f);
        assert_(crop.image.data == pyramid.image(0).data);
    }
}


void run()
{
    test_find_input_intensity_quantile();
    test_normalize_brightness();
    test_image_pyramid();
    test_crop();
}

} // namespace neuralnet_tracker_tests