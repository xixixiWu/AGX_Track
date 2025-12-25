#include "BYTETracker.h"
#include <fstream>

// static vector<string> CLASSES{
//      "people","car","rider","bike","large_vehicle","UAV","tank","military","architecture","m_vehicles","u_paltform","target","tricycle","chair","light_paltform"
// };
static vector<string> CLASSES{
                              "person"};
// drawTrackSC
static std::unordered_map<std::string, int> CLASS2ID;
static std::unordered_map<int, std::string> ID2CLASS;

BYTETracker::BYTETracker(const int& n_classes,
                         const int& frame_rate,
                         const int& track_buffer,
                         const float& high_det_thresh,
                         const float& new_track_thresh,
                         const float& high_match_thresh,
                         const float& low_match_thresh,
                         const float& unconfirmed_match_thresh) :
    m_high_det_thresh(high_det_thresh),   // >m_track_thresh as high(1st)
    m_new_track_thresh(new_track_thresh),  // >m_high_thresh as new track
    m_high_match_thresh(high_match_thresh),  // first match threshold
    m_low_match_thresh(low_match_thresh),  // second match threshold
    m_unconfirmed_match_thresh(unconfirmed_match_thresh)  // unconfired match to remain dets
{
    // ----- number of object classes
    this->m_N_CLASSES = n_classes;
    std::cout << "Total " << n_classes << " classes of object to be tracked.\n";

    this->m_frame_id = 0;
    //this->m_max_time_lost = int(frame_rate / 30.0 * track_buffer);
    this->m_max_time_lost = track_buffer;
    std::cout << "Max lost time(number of frames): " << m_max_time_lost << std::endl;
    std::cout << "MCMOT tracker inited done" << std::endl;
}


BYTETracker::~BYTETracker()
{
}

std::unordered_map<int, std::vector<STrack>> BYTETracker::updateMCMOT(std::vector<DetResult>& objects)
{
    ////////////////// Step 1: Get detections //////////////////
    this->m_frame_id++;

    // ---------- Track's track id initialization
    if (this->m_frame_id == 1)
    {
        STrack::init_trackid_dict(this->m_N_CLASSES);
    }

    std::unordered_map<int, std::vector<STrack>> activated_stracks;
    std::unordered_map<int, std::vector<STrack>> refind_stracks;
    std::unordered_map<int, std::vector<STrack>> removed_stracks;
    std::unordered_map<int, std::vector<STrack>> lost_stracks;
    std::unordered_map<int, std::vector<STrack>> output_stracks;

    std::unordered_map<int, std::vector<STrack*>> unconfirmed;
    std::unordered_map<int, std::vector<STrack*>> tracked_stracks;
    std::unordered_map<int, std::vector<STrack*>> strack_pool;

    std::unordered_map<int, std::vector<std::vector<float>>> bboxes_dict;
    std::unordered_map<int, std::vector<float>> scores_dict;

    if (objects.size() > 0)
    {
        for (int i = 0; i < objects.size(); i++)
        {
            std::vector<float> tlbr_;
            tlbr_.resize(4);
            tlbr_[0] = objects[i].bbox.x;                           // x1
            tlbr_[1] = objects[i].bbox.y;                           // y1
            tlbr_[2] = objects[i].bbox.x + objects[i].bbox.width;    // x2
            tlbr_[3] = objects[i].bbox.y + objects[i].bbox.height;   // y2

            const float& score = objects[i].conf;
            const int& cls_id = objects[i].lable;

            // printf("-----------------class id : %d \n", cls_id);

            bboxes_dict[cls_id].push_back(tlbr_);
            scores_dict[cls_id].push_back(score);
        }
    }

    // ---------- Processing each object classes
    // ----- Build bbox_dict and score_dict
    for (int cls_id = 0; cls_id < this->m_N_CLASSES; ++cls_id) {

        // class bboxes
        std::vector<std::vector<float>>& cls_bboxes = bboxes_dict[cls_id];

        // class scores
        const std::vector<float>& cls_scores = scores_dict[cls_id];

        // skip classes of empty detections of objects
        if (cls_bboxes.size() == 0)
        {
            continue;
        }

        // temporary containers
        vector<STrack> cls_dets;
        vector<STrack> cls_dets_low;
        vector<STrack> cls_dets_remain;
        vector<STrack> cls_tracked_tracks_tmp;
        vector<STrack> cls_res_a, cls_res_b;
        vector<STrack*> cls_unmatched_tracks;

        // detections classifications
        for (int i = 0; i < cls_bboxes.size(); ++i)
        {
            std::vector<float>& tlbr_ = cls_bboxes[i];
            const float& score = cls_scores[i];

            STrack strack(STrack::tlbr_to_tlwh(tlbr_), score, cls_id);
            if (score > this->m_high_det_thresh)  // high confidence dets
            {
                cls_dets.push_back(strack);
            }
            else  // low confidence dets
            {
                cls_dets_low.push_back(strack);
            }
        }


        for (int i = 0; i < this->m_tracked_stracks_dict[cls_id].size(); i++)
        {

            if (!this->m_tracked_stracks_dict[cls_id][i].is_activated)
                unconfirmed[cls_id].push_back(&this->m_tracked_stracks_dict[cls_id][i]);
            else
                tracked_stracks[cls_id].push_back(&this->m_tracked_stracks_dict[cls_id][i]);
        }

        ////////////////// Step 2: First association, with IoU //////////////////
        strack_pool[cls_id] = joint_stracks(tracked_stracks[cls_id], this->m_lost_stracks_dict[cls_id]);
        STrack::multi_predict(strack_pool[cls_id], this->m_kalman_filter);

        std::vector< std::vector<float> > dists;
        int dist_size = 0, dist_size_size = 0;
        dists = iou_distance(strack_pool[cls_id], cls_dets, dist_size, dist_size_size);


        std::vector< std::vector<int> > matches;
        std::vector<int> u_track, u_detection;
        linear_assignment(dists, dist_size, dist_size_size, this->m_high_match_thresh, matches, u_track, u_detection);

        for (int i = 0; i < matches.size(); i++)
        {
            STrack* track = strack_pool[cls_id][matches[i][0]];
            STrack* det = &cls_dets[matches[i][1]];
            if (track->state == TrackState::Tracked)
            {
                track->update(*det, this->m_frame_id);
                activated_stracks[cls_id].push_back(*track);
            }
            else
            {
                track->re_activate(*det, this->m_frame_id, false);
                refind_stracks[cls_id].push_back(*track);
            }
        }

        ////////////////// Step 3: Second association, using low score dets //////////////////
        for (int i = 0; i < u_detection.size(); i++)
        {
            cls_dets_remain.push_back(cls_dets[u_detection[i]]);
        }
        cls_dets.clear();
        cls_dets.assign(cls_dets_low.begin(), cls_dets_low.end());

        for (int i = 0; i < u_track.size(); i++)
        {
            if (strack_pool[cls_id][u_track[i]]->state == TrackState::Tracked)
            {
                cls_unmatched_tracks.push_back(strack_pool[cls_id][u_track[i]]);
            }
        }
        dists.clear();
        dists = iou_distance(cls_unmatched_tracks, cls_dets, dist_size, dist_size_size);

        matches.clear();
        u_track.clear();
        u_detection.clear();
        linear_assignment(dists, dist_size, dist_size_size, this->m_low_match_thresh, matches, u_track, u_detection);
        for (int i = 0; i < matches.size(); i++)
        {
            STrack* track = cls_unmatched_tracks[matches[i][0]];
            STrack* det = &cls_dets[matches[i][1]];
            if (track->state == TrackState::Tracked)
            {
                track->update(*det, this->m_frame_id);
                activated_stracks[cls_id].push_back(*track);
            }
            else
            {
                track->re_activate(*det, this->m_frame_id, false);
                refind_stracks[cls_id].push_back(*track);
            }
        }

        for (int i = 0; i < u_track.size(); i++)
        {
            STrack* track = cls_unmatched_tracks[u_track[i]];
            if (track->state != TrackState::Lost)
            {
                track->mark_lost();
                lost_stracks[cls_id].push_back(*track);
            }
        }

        // Deal with unconfirmed tracks, usually tracks with only one beginning frame
        cls_dets.clear();
        cls_dets.assign(cls_dets_remain.begin(), cls_dets_remain.end());

        dists.clear();
        dists = iou_distance(unconfirmed[cls_id], cls_dets, dist_size, dist_size_size);

        matches.clear();
        std::vector<int> u_unconfirmed;
        u_detection.clear();
        linear_assignment(dists, dist_size, dist_size_size, this->m_unconfirmed_match_thresh, matches, u_unconfirmed, u_detection);

        for (int i = 0; i < matches.size(); i++)
        {
            STrack* track = unconfirmed[cls_id][matches[i][0]];
            STrack* det = &cls_dets[matches[i][1]];
            track->update(*det, this->m_frame_id);
            activated_stracks[cls_id].push_back(*track);
        }

        for (int i = 0; i < u_unconfirmed.size(); i++)
        {
            STrack* track = unconfirmed[cls_id][u_unconfirmed[i]];
            track->mark_removed();
            removed_stracks[cls_id].push_back(*track);
        }

        ////////////////// Step 4: Init new stracks //////////////////
        for (int i = 0; i < u_detection.size(); i++)
        {
            STrack* track = &cls_dets[u_detection[i]];
            if (track->score < this->m_new_track_thresh)
                continue;
            track->activate(this->m_kalman_filter, this->m_frame_id);
            activated_stracks[cls_id].push_back(*track);
        }

        ////////////////// Step 5: Update state //////////////////
        for (int i = 0; i < this->m_lost_stracks_dict[cls_id].size(); i++)
        {
            STrack& track = this->m_lost_stracks_dict[cls_id][i];
            if (this->m_frame_id - track.end_frame() > this->m_max_time_lost)
            {
                track.mark_removed();
                removed_stracks[cls_id].push_back(track);
            }
        }

        for (int i = 0; i < this->m_tracked_stracks_dict[cls_id].size(); i++)
        {
            if (this->m_tracked_stracks_dict[cls_id][i].state == TrackState::Tracked)
            {
                cls_tracked_tracks_tmp.push_back(this->m_tracked_stracks_dict[cls_id][i]);
            }
        }
        this->m_tracked_stracks_dict[cls_id].clear();
        this->m_tracked_stracks_dict[cls_id].assign(cls_tracked_tracks_tmp.begin(), cls_tracked_tracks_tmp.end());

        this->m_tracked_stracks_dict[cls_id] = joint_stracks(this->m_tracked_stracks_dict[cls_id], activated_stracks[cls_id]);
        this->m_tracked_stracks_dict[cls_id] = joint_stracks(this->m_tracked_stracks_dict[cls_id], refind_stracks[cls_id]);

        //std::cout << activated_stracks.size() << std::endl;
        this->m_lost_stracks_dict[cls_id] = sub_stracks(this->m_lost_stracks_dict[cls_id], this->m_tracked_stracks_dict[cls_id]);
        for (int i = 0; i < lost_stracks[cls_id].size(); i++)
        {
            this->m_lost_stracks_dict[cls_id].push_back(lost_stracks[cls_id][i]);
        }

        this->m_lost_stracks_dict[cls_id] = sub_stracks(this->m_lost_stracks_dict[cls_id], this->m_removed_stracks_dict[cls_id]);
        for (int i = 0; i < removed_stracks[cls_id].size(); i++)
        {
            this->m_removed_stracks_dict[cls_id].push_back(removed_stracks[cls_id][i]);
        }

        remove_duplicate_stracks(cls_res_a, cls_res_b, this->m_tracked_stracks_dict[cls_id], this->m_lost_stracks_dict[cls_id]);

        this->m_tracked_stracks_dict[cls_id].clear();
        this->m_tracked_stracks_dict[cls_id].assign(cls_res_a.begin(), cls_res_a.end());

        this->m_lost_stracks_dict[cls_id].clear();
        this->m_lost_stracks_dict[cls_id].assign(cls_res_b.begin(), cls_res_b.end());

        for (int i = 0; i < this->m_tracked_stracks_dict[cls_id].size(); i++)
        {
            if (this->m_tracked_stracks_dict[cls_id][i].is_activated)
            {
                output_stracks[cls_id].push_back(this->m_tracked_stracks_dict[cls_id][i]);
            }
        }
    }
    return output_stracks;
}

std::vector<STrack> BYTETracker::update(const std::vector<DetResult>& objects)
{
    ////////////////// Step 1: Get detections //////////////////
    this->m_frame_id++;

    std::vector<STrack> activated_stracks;
    std::vector<STrack> refind_stracks;
    std::vector<STrack> removed_stracks;
    std::vector<STrack> lost_stracks;
    std::vector<STrack> detections;
    std::vector<STrack> detections_low;

    std::vector<STrack> detections_cp;
    std::vector<STrack> tracked_stracks_swap;
    std::vector<STrack> resa, resb;
    std::vector<STrack> output_stracks;

    std::vector<STrack*> unconfirmed;
    std::vector<STrack*> tracked_stracks;
    std::vector<STrack*> strack_pool;
    std::vector<STrack*> r_tracked_stracks;

    STrack::init_trackid_dict(this->m_N_CLASSES);

    if (objects.size() > 0)
    {
        for (int i = 0; i < objects.size(); i++)
        {
            std::vector<float> tlbr_;
            tlbr_.resize(4);
            tlbr_[0] = objects[i].bbox.x;                           // x1
            tlbr_[1] = objects[i].bbox.y;                           // y1
            tlbr_[2] = objects[i].bbox.x + objects[i].bbox.width;    // x2
            tlbr_[3] = objects[i].bbox.y + objects[i].bbox.height;   // y2

            const float& score = objects[i].conf;

            STrack strack(STrack::tlbr_to_tlwh(tlbr_), score, objects[i].lable);
            if (score >= this->m_high_det_thresh)
            {
                detections.push_back(strack);
            }
            else
            {
                detections_low.push_back(strack);
            }
        }
    }

    for (int i = 0; i < this->m_tracked_stracks.size(); i++)
    {
        if (!this->m_tracked_stracks[i].is_activated)
            unconfirmed.push_back(&this->m_tracked_stracks[i]);
        else
            tracked_stracks.push_back(&this->m_tracked_stracks[i]);
    }

    ////////////////// Step 2: First association, with IoU //////////////////
    strack_pool = joint_stracks(tracked_stracks, this->m_lost_stracks);
    STrack::multi_predict(strack_pool, this->m_kalman_filter);

    std::vector< std::vector<float> > dists;
    int dist_size = 0, dist_size_size = 0;
    dists = iou_distance(strack_pool, detections, dist_size, dist_size_size);

    std::vector< std::vector<int> > matches;
    std::vector<int> u_track, u_detection;
    linear_assignment(dists, dist_size, dist_size_size, this->m_high_match_thresh, matches, u_track, u_detection);

    for (int i = 0; i < matches.size(); i++)
    {
        STrack* track = strack_pool[matches[i][0]];
        STrack* det = &detections[matches[i][1]];
        if (track->state == TrackState::Tracked)
        {
            track->update(*det, this->m_frame_id);
            activated_stracks.push_back(*track);
        }
        else
        {
            track->re_activate(*det, this->m_frame_id, false);
            refind_stracks.push_back(*track);
        }
    }

    ////////////////// Step 3: Second association, using low score dets //////////////////
    for (int i = 0; i < u_detection.size(); i++)
    {
        detections_cp.push_back(detections[u_detection[i]]);
    }
    detections.clear();
    detections.assign(detections_low.begin(), detections_low.end());

    for (int i = 0; i < u_track.size(); i++)
    {
        if (strack_pool[u_track[i]]->state == TrackState::Tracked)
        {
            r_tracked_stracks.push_back(strack_pool[u_track[i]]);
        }
    }

    dists.clear();
    dists = iou_distance(r_tracked_stracks, detections, dist_size, dist_size_size);

    matches.clear();
    u_track.clear();
    u_detection.clear();
    linear_assignment(dists, dist_size, dist_size_size, 0.5, matches, u_track, u_detection);

    for (int i = 0; i < matches.size(); i++)
    {
        STrack* track = r_tracked_stracks[matches[i][0]];
        STrack* det = &detections[matches[i][1]];
        if (track->state == TrackState::Tracked)
        {
            track->update(*det, this->m_frame_id);
            activated_stracks.push_back(*track);
        }
        else
        {
            track->re_activate(*det, this->m_frame_id, false);
            refind_stracks.push_back(*track);
        }
    }

    for (int i = 0; i < u_track.size(); i++)
    {
        STrack* track = r_tracked_stracks[u_track[i]];
        if (track->state != TrackState::Lost)
        {
            track->mark_lost();
            lost_stracks.push_back(*track);
        }
    }

    // Deal with unconfirmed tracks, usually tracks with only one beginning frame
    detections.clear();
    detections.assign(detections_cp.begin(), detections_cp.end());

    dists.clear();
    dists = iou_distance(unconfirmed, detections, dist_size, dist_size_size);

    matches.clear();
    std::vector<int> u_unconfirmed;
    u_detection.clear();
    linear_assignment(dists, dist_size, dist_size_size, 0.7, matches, u_unconfirmed, u_detection);

    for (int i = 0; i < matches.size(); i++)
    {
        unconfirmed[matches[i][0]]->update(detections[matches[i][1]], this->m_frame_id);
        activated_stracks.push_back(*unconfirmed[matches[i][0]]);
    }
    for (int i = 0; i < u_unconfirmed.size(); i++)
    {
        STrack* track = unconfirmed[u_unconfirmed[i]];
        track->mark_removed();
        removed_stracks.push_back(*track);
    }

    ////////////////// Step 4: Init new stracks //////////////////
    for (int i = 0; i < u_detection.size(); i++)
    {
        STrack* track = &detections[u_detection[i]];
        if (track->score < this->m_new_track_thresh)
            continue;
        track->activate(this->m_kalman_filter, this->m_frame_id);
        activated_stracks.push_back(*track);
    }

    ////////////////// Step 5: Update state //////////////////
    for (int i = 0; i < this->m_lost_stracks.size(); i++)
    {
        if (this->m_frame_id - this->m_lost_stracks[i].end_frame() > this->m_max_time_lost)
        {
            this->m_lost_stracks[i].mark_removed();
            removed_stracks.push_back(this->m_lost_stracks[i]);
        }
    }

    for (int i = 0; i < this->m_tracked_stracks.size(); i++)
    {
        if (this->m_tracked_stracks[i].state == TrackState::Tracked)
        {
            tracked_stracks_swap.push_back(this->m_tracked_stracks[i]);
        }
    }
    this->m_tracked_stracks.clear();
    this->m_tracked_stracks.assign(tracked_stracks_swap.begin(), tracked_stracks_swap.end());

    this->m_tracked_stracks = joint_stracks(this->m_tracked_stracks, activated_stracks);
    this->m_tracked_stracks = joint_stracks(this->m_tracked_stracks, refind_stracks);

    //std::cout << activated_stracks.size() << std::endl;

    this->m_lost_stracks = sub_stracks(this->m_lost_stracks, this->m_tracked_stracks);
    for (int i = 0; i < lost_stracks.size(); i++)
    {
        this->m_lost_stracks.push_back(lost_stracks[i]);
    }

    this->m_lost_stracks = sub_stracks(this->m_lost_stracks, this->m_removed_stracks);
    for (int i = 0; i < removed_stracks.size(); i++)
    {
        this->m_removed_stracks.push_back(removed_stracks[i]);
    }

    remove_duplicate_stracks(resa, resb, this->m_tracked_stracks, this->m_lost_stracks);

    this->m_tracked_stracks.clear();
    this->m_tracked_stracks.assign(resa.begin(), resa.end());
    this->m_lost_stracks.clear();
    this->m_lost_stracks.assign(resb.begin(), resb.end());

    for (int i = 0; i < this->m_tracked_stracks.size(); i++)
    {
        if (this->m_tracked_stracks[i].is_activated)
        {
            output_stracks.push_back(this->m_tracked_stracks[i]);
        }
    }
    return output_stracks;
}

// draw tracking
void BYTETracker::initMappings()
{
    for (int i = 0; i < CLASSES.size(); ++i)
    {
        CLASS2ID[CLASSES[i]] = i;
        ID2CLASS[i] = CLASSES[i];
      //  cout << "ID2CLASS[" << i << "]:" << ID2CLASS[i] << endl;
    }
}


void BYTETracker::drawTrackSC(const std::vector<STrack>& output_stracks,const int& num_frames, const int& total_ms, cv::Mat& img)
{
    float img_area = img.cols * img.rows;
    float bbox_area;
    float area_ratio;
    for (int i = 0; i < output_stracks.size(); ++i)
    {
        cv::Scalar s = BYTETracker::get_color(output_stracks[i].track_id);
        const std::vector<float>& tlwh = output_stracks[i].tlwh;
        bbox_area = tlwh[2] * tlwh[3];
        area_ratio = (bbox_area / img_area) * 100.0f;
        std::string area_text = "Area: " + std::to_string(area_ratio).substr(0, 5) + "%";

        putText(img, ID2CLASS[output_stracks[i].class_id]+ cv::format(": %d", output_stracks[i].track_id), cv::Point((int)tlwh[0], (int)tlwh[1] - 5), 0, 1.5, cv::Scalar(0, 255, 255), 4, cv::LINE_AA);
        // Draw bounding box
        cv::rectangle(img, cv::Rect((int)tlwh[0], (int)tlwh[1], (int)tlwh[2], (int)tlwh[3]), s, 4);
        putText(img,area_text,cv::Point((int)tlwh[0], (int)tlwh[1] + (int)tlwh[3] + 30),
                0, 1.2, cv::Scalar(200, 200, 0),
                3, cv::LINE_AA);
     //   cv::putText(img, cv::format("frame: %d",num_frames), cv::Point(0, 30), 0, 1.5, cv::Scalar(0, 0, 255), 4, cv::LINE_AA);

    //     frame_buffer.push_back(img.clone());

    //     if (frame_buffer.size() > BUFFER_SIZE) {
    //         frame_buffer.pop_front();
    //     }

    //     if (area_ratio < AREA_THRESHOLD) {
    //         small_area_counters[output_stracks[i].track_id]++;
    //         std::cout<<small_area_counters[output_stracks[i].track_id]<<endl;
    //         if (small_area_counters[output_stracks[i].track_id] == ALERT_THRESHOLD) {

    //             if (!is_saving) {
    //                 is_saving = true;
    //                 save_thread = std::thread([this, track_id = output_stracks[i].track_id, img_copy = img.clone()]() {
    //                     std::string save_path_ = "/home/moemil/Desktop/img/";
    //                     auto now = std::chrono::system_clock::now();
    //                     auto in_time_t = std::chrono::system_clock::to_time_t(now);
    //                     std::stringstream ss;
    //                     ss << std::put_time(std::localtime(&in_time_t), "%Y%m%d_%H%M%S");
    //                     std::string dir_name = save_path_+"target_" + std::to_string(track_id) + "_" + ss.str();
    //                     if(mkdir(dir_name.c_str(), 0777)==-1)
    //                         {
    //                         std::cerr<<"mkdir faild:"<<strerror(errno)<<std::endl;
    //                     }else{
    //                         std::cout<<"directory created successfully."<<std::endl;
    //                     }

    //                     std::cout << "Saving " << frame_buffer.size() << " frames for target "
    //                               << track_id << " in directory: " << dir_name << std::endl;

    //                     for (size_t i = 0; i < frame_buffer.size(); i++) {
    //                         std::string filename = dir_name + "/frame_" + std::to_string(i) + ".jpg";
    //                         cv::imwrite(filename, frame_buffer[i]);
    //                     }
    //                     std::lock_guard<std::mutex> lock(save_mutex);
    //                     is_saving = false;
    //                 });

    //                 save_thread.detach();
    //             }
    //         }
    //     } else {
    //         small_area_counters[output_stracks[i].track_id] = 0;
    //     }
     }
}


void BYTETracker::drawTrackMC(const std::unordered_map<int, std::vector<STrack>>& output_stracks_dict,
                              const int& num_frames, const int& total_ms, cv::Mat& img)
{
    int total_obj_count = 0;

    // hash table traversing
    for (std::set<int>::iterator it = cls_id_set.begin(); it != cls_id_set.end(); it++)
    {
        const std::vector<STrack>& output_stracks = output_stracks_dict.at(*it);
        total_obj_count += (int)output_stracks.size();
        for (int i = 0; i < output_stracks.size(); ++i)
        {
            cv::Scalar s = BYTETracker::get_color(output_stracks[i].track_id);
            const std::vector<float>& tlwh = output_stracks[i].tlwh;
            //const int& x0 = tlwh[0];

            // std::cout << "output_stracks.class_id: " << output_stracks[i].class_id << std::endl;

            // Draw class name
            cv::putText(img,
                        // ID2CLASS[output_stracks[i].class_id],
                        ID2CLASS[*it],
                        cv::Point((int)tlwh[0], (int)tlwh[1] - 5),
                        0,
                        0.6,
                        cv::Scalar(0, 255, 255),
                        2,
                        cv::LINE_AA);

            // Draw track id
            cv::putText(img,
                        cv::format("%d", output_stracks[i].track_id),  // track id
                        cv::Point((int)tlwh[0], (int)tlwh[1] - 15),
                        0,
                        0.6,
                        cv::Scalar(0, 255, 255),
                        2,
                        cv::LINE_AA);

            // Draw bounding box
            cv::rectangle(img, cv::Rect((int)tlwh[0], (int)tlwh[1], (int)tlwh[2], (int)tlwh[3]), s, 3);
        }
    }

    cv::putText(img,
                cv::format("frame: %d fps: %d num: %d",num_frames, total_ms, total_obj_count),cv::Point(0, 30),
                0,1.2,cv::Scalar(0, 0, 255),2,cv::LINE_AA);
}
