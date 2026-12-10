/* Copyright (c) 2026, Adrian Lopez <adrianlopezroche@gmail.com>
 *
 * Permission to use, copy, modify, and/or distribute this software for any
 * purpose with or without fee is hereby granted, provided that the above
 * copyright notice and this permission notice appear in all copies.
 */
#pragma once

#include <QThread>
#include <QCoreApplication>
#include <QHBoxLayout>
#include <QMutex>
#include <unordered_map>
#include <string>
#include "api/plugin-api.hpp"
#include "cv/video-widget.hpp"
#include "video/camera.hpp"
#include "compat/timer.hpp"
#include "aruco/markerdetector.h"
#include "aruco/arucofidmarkers.h"
#include "papertracker-dialog.h"
#include "anglecoveragetracker.h"
#include "marker-model.h"
#include "marker-detection-info.h"

using papertracker::marker_detection_info;

class PaperTrackerDialog;

class PaperTracker : protected virtual QThread, public ITracker
{
    Q_DECLARE_TR_FUNCTIONS(PaperTracker)

public:
    PaperTracker();
    ~PaperTracker() override;
    module_status start_tracker(QFrame *) override;
    void data(double *data) override;
    void run() override;
    bool tracking_started() const;
    void update_settings();
    bool restart_required() const;

private:
    struct frame_data_ {
        /* List of markers returned by ArUco detector.
        */
        std::vector<aruco::Marker> returned_markers;

        /* Temporary list of markers.
        */
        std::vector<aruco::Marker> temp_markers;

        /* Temporary list of rotation vectors.
        */
        std::vector<cv::Vec3d> temp_rvecs;

        /* Temporary list of translation vectors.
        */
        std::vector<cv::Vec3d> temp_tvecs;

        /* Temporary list of marker weights.
        */
        std::vector<double> temp_weights;

        /* IDs of markers that are candidates for exclusion (no duplicates). A vector rather than a hash set
           avoids per-insert node allocations; marker counts are small.
        */
        std::vector<int> excluded_markers;

        /* Markers to use for pose estimation.
        */
        std::vector<size_t> selected_markers;

        /* Lists of values returned by solvePnPGeneric.
        */
        std::vector<cv::Vec3d> pnp_rvecs;
        std::vector<cv::Vec3d> pnp_tvecs;
        std::vector<double> pnp_reprojection_errors;

        /* Detected markers whose detections have been stable long enough to be used for model updates.
        */
        std::vector<marker_detection_info> stable_markers;

        /* IDs of markers not yet in the model that may be added to it this frame (automatic ID detection only).
        */
        std::vector<int> admitted_new_markers;

        /* Full-frame grayscale buffer. The grayscale copy of the detection image (used for corner refinement)
           is written into a sub-region of it so that changes in ROI size don't cause reallocation.
        */
        cv::Mat gray;

        /* IDs of markers expected to be visible for the current head pose.
        */
        std::vector<int> expected_ids;

        /* Scratch buffers for key marker identification.
        */
        std::vector<size_t> row_markers;
        std::vector<size_t> key_markers;
        std::vector<std::array<cv::Point2f, 4>> marker_corners;
        std::vector<float> symmetry_extents;
        cv::Mat symmetry_image;

        frame_data_() {
            const size_t reserve_count = 16;

            returned_markers.reserve(reserve_count);
            temp_markers.reserve(reserve_count);

            temp_rvecs.reserve(reserve_count);
            temp_tvecs.reserve(reserve_count);
            temp_weights.reserve(reserve_count);

            excluded_markers.reserve(reserve_count);
            selected_markers.reserve(reserve_count);

            pnp_rvecs.reserve(2);
            pnp_tvecs.reserve(2);
            pnp_reprojection_errors.reserve(2);

            stable_markers.reserve(reserve_count);
            admitted_new_markers.reserve(reserve_count);
            expected_ids.reserve(reserve_count);
            row_markers.reserve(reserve_count);
            key_markers.reserve(2);
            marker_corners.reserve(reserve_count);
            symmetry_extents.reserve(reserve_count * 2);
        }
    } frame_data;

    cv::Vec3d head_rvec;
    cv::Vec3d head_tvec;
    cv::Vec3d key_marker_local_rvec;
    cv::Vec3d key_marker_local_tvec;
    aruco::MarkerDetector detector;
    papertracker_dictionary current_dictionary;
    std::unique_ptr<video::impl::camera> camera;
    cv::Matx33d camera_matrix;
    std::vector<double> dist_coeffs;
    bool has_key_marker;
    int key_marker_id;
    std::vector<marker_detection_info> detected_markers;
    std::vector<cv::Vec3d> starting_rvecs;
    std::vector<cv::Vec3d> starting_tvecs;
    cv::Vec3d starting_head_origin;
    cv::Vec3d current_head_origin;
    double last_marker_height_cm;
    double last_head_circumference_cm;
    std::vector<int> marker_highlight_set;
    double threshold_window_scale = 1.0;
    papertracker::AngleCoverageTracker visited_angles;
    cv::Rect2i last_roi;
    papertracker::AngleCoverageBin last_bin;
    papertracker::MarkerModel marker_model;
    papertracker_settings s;
    papertracker_static_settings static_settings;
    std::unique_ptr<cv_video_widget> videoWidget;
    std::unique_ptr<QHBoxLayout> layout;
    Timer fps_timer;
    Timer last_detection_timer;
    double fps = 0;
    std::string osd_label;
    double no_detection_timeout = 0;
    QMutex camera_mtx;
    QMutex data_mtx;
    QMutex settings_update_mtx;
    bool started_;
    bool use_fixed_threshold;
    unsigned int adaptive_size_pos;
    int consecutive_transformation_error_frames;

    struct marker_streak {
        uint64_t last_seen_frame;
        uint64_t count;
    };

    std::unordered_map<int, marker_streak> marker_streaks;
    uint64_t frame_number = 0;

    bool open_camera();
    bool process_frame(cv::Mat& frame, const cv::Rect2i *roi = nullptr);
    void cycle_threshold_params();
    void set_threshold_params(bool fixed_threshold, int adaptive_size);
    void apply_contrast_method();
    void detect_markers_optimal(const cv::Mat& image, std::vector<aruco::Marker> &best_markers);
    cv::Matx33d build_camera_matrix(int image_width, int image_height, double diagonal_fov);
    const std::vector<size_t> &get_key_markers(const std::vector<marker_detection_info> &detection_info);
    cv::Vec3d get_approximate_head_origin(const std::vector<cv::Vec3d> &marker_rvecs, const std::vector<cv::Vec3d> &marker_tvecs);
    std::pair<cv::Vec3d, cv::Vec3d> get_head_pose_from_marker_transform(cv::Vec3d &rvec_measured, cv::Vec3d &tvec_measured);
    void update_marker_streaks(const std::vector<marker_detection_info> &detections);
    double get_marker_stability_score(int id) const;
    bool is_marker_stable(int id) const;
    size_t max_model_markers() const;
    bool limit_initial_markers(std::vector<marker_detection_info> &detections, const std::vector<size_t> &key_markers);
    const std::vector<marker_detection_info> &get_stable_markers(const std::vector<marker_detection_info> &detections);
    bool update_marker_model_at_pose(const cv::Vec3d &pose_rvec, const std::vector<marker_detection_info> &detections, int max_visits, double marker_size_cm);
    cv::Rect2f get_marker_detected_region(const std::vector<marker_detection_info> &markers);
    bool markers_disappeared(const std::vector<int> &expected, const std::vector<marker_detection_info> &detected);
    void draw_head_indicator(cv::Mat &image);
    void draw_marker_border(cv::Mat &image, const std::array<cv::Point2f, 4> &image_points, int id, const cv::Scalar &marker_border = cv::Scalar(0, 0, 255));
    void update_fps();

    friend class PaperTrackerDialog;
};

class PaperTrackerMetadata : public Metadata
{
    Q_OBJECT

    QString name() override { return tr("PaperTracker"); }
    QIcon icon() override { return QIcon(":/images/papertracker.png"); }
};

