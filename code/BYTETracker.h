#pragma once

#include "STrack.h"
#include "yolov10_tensorrt.h"
#include <deque>
#include <unordered_map>
#include <sys/stat.h>
#include <opencv2/imgcodecs.hpp>
#include<thread>
#include <mutex>
#include <QMessageBox>
#include<QDir>
class BYTETracker
{
// public:
//     // 添加成员变量用于检查状态
//     std::unordered_map<int, int> small_area_counters;  // 目标ID -> 连续小面积帧数
//     std::deque<cv::Mat> frame_buffer;                 // 历史帧缓存
//     const int BUFFER_SIZE = 200;                      // 缓存大小
//     const int ALERT_THRESHOLD = 30;                   // 警报阈值
//     const float AREA_THRESHOLD = 50.0f;                // 面积阈值(%)


public:
    BYTETracker(
        const int& n_classes,
        const int& frame_rate,
        const int& track_buffer,
		const float& high_det_thresh,
		const float& new_track_thresh,
		const float& high_match_thresh,
		const float& low_match_thresh,
		const float& unconfirmed_match_thresh
	);
	~BYTETracker();

	vector<STrack> update(const vector<DetResult>& objects);
	// add MCMOT
    std::unordered_map<int, std::vector<STrack>> updateMCMOT(std::vector<DetResult>& objects);

	Scalar get_color(int idx);

	// draw tracking
	void initMappings();
	void drawTrackSC(const std::vector<STrack>& output_stracks, const int& num_frames, const int& total_ms, cv::Mat& img);
    void drawTrackMC(const std::unordered_map<int, std::vector<STrack>>& output_stracks_dict, const int& num_frames, const int& total_ms, cv::Mat& img);

private:
	vector<STrack*> joint_stracks(vector<STrack*> &tlista, vector<STrack> &tlistb);
	vector<STrack> joint_stracks(vector<STrack> &tlista, vector<STrack> &tlistb);

	vector<STrack> sub_stracks(vector<STrack> &tlista, vector<STrack> &tlistb);
	void remove_duplicate_stracks(vector<STrack> &resa, vector<STrack> &resb, vector<STrack> &stracksa, vector<STrack> &stracksb);

	void linear_assignment(vector<vector<float> > &cost_matrix, int cost_matrix_size, int cost_matrix_size_size, float thresh,
		vector<vector<int> > &matches, vector<int> &unmatched_a, vector<int> &unmatched_b);
	vector<vector<float> > iou_distance(vector<STrack*> &atracks, vector<STrack> &btracks, int &dist_size, int &dist_size_size);
	vector<vector<float> > iou_distance(vector<STrack> &atracks, vector<STrack> &btracks);
	vector<vector<float> > ious(vector<vector<float> > &atlbrs, vector<vector<float> > &btlbrs);

    double lapjv(const vector<vector<float> > &cost, vector<int> &rowsol, vector<int> &colsol,
		bool extend_cost = false, float cost_limit = LONG_MAX, bool return_cost = true);
	
private:
	float m_high_det_thresh;
	float m_new_track_thresh;
	float m_high_match_thresh;
	float m_low_match_thresh;
	float m_unconfirmed_match_thresh;
	int m_frame_id;
	int m_max_time_lost;

	// tracking object class number
    int m_N_CLASSES;

	// 3 containers of the tracker
	std::vector<STrack> m_tracked_stracks;
	std::vector<STrack> m_lost_stracks;
	std::vector<STrack> m_removed_stracks;

    std::unordered_map<int, std::vector<STrack>> m_tracked_stracks_dict;
    std::unordered_map<int, std::vector<STrack>> m_lost_stracks_dict;
    std::unordered_map<int, std::vector<STrack>> m_removed_stracks_dict;

	byte_kalman::KalmanFilter m_kalman_filter;

	// cls_id_set
    std::set<int> cls_id_set;

    // std::mutex save_mutex;
    // bool is_saving = false;
    // std::thread save_thread;
    // std::mutex buffer_mutex;               // 缓冲区互斥锁

};
