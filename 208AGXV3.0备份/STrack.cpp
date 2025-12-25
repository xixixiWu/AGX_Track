#include "STrack.h"

std::unordered_map<int, int> STrack::static_track_id_dict;
// 构造函数，初始化目标跟踪对象的参数
STrack::STrack(const std::vector<float>& tlwh_, const float& score, const int& cls_id)
{
	_tlwh.resize(4);// 初始化_tlwh大小为4
	_tlwh.assign(tlwh_.begin(), tlwh_.end());// 复制给定的目标边界框信息

	is_activated = false;// 标记跟踪器是否激活
	track_id = 0;// 初始化跟踪ID
	state = TrackState::New;// 初始状态为新跟踪
	
	tlwh.resize(4);// 初始化tlwh大小为4
	tlbr.resize(4);// 初始化tlbr大小为4

	static_tlwh();// 计算tlwh坐标
	static_tlbr();// 计算tlbr坐标
	frame_id = 0;// 初始化帧ID
	tracklet_len = 0;// 初始化跟踪长度

    this->class_id = cls_id;
	this->score = score;// 设置目标置信度
	start_frame = 0;// 初始化开始帧

}

STrack::~STrack()
{
}

void STrack::init_trackid_dict(const int n_classes)
{
	for (int i = 0; i < n_classes; i++) {
		static_track_id_dict[i] = 0; // 初始化每个类别的ID从0开始
    }
}

// 激活一个新跟踪
void STrack::activate(byte_kalman::KalmanFilter &kalman_filter, int frame_id)
{
	this->kalman_filter = kalman_filter;// 使用给定的卡尔曼滤波器
	this->track_id = STrack::next_id(this->class_id);// 分配新的跟踪ID
	// 将tlwh转换为xyah（中心点+宽高比）
	vector<float> _tlwh_tmp(4);
	_tlwh_tmp[0] = this->_tlwh[0];
	_tlwh_tmp[1] = this->_tlwh[1];
	_tlwh_tmp[2] = this->_tlwh[2];
	_tlwh_tmp[3] = this->_tlwh[3];
	vector<float> xyah = tlwh_to_xyah(_tlwh_tmp);
	DETECTBOX xyah_box;
	xyah_box[0] = xyah[0];
	xyah_box[1] = xyah[1];
	xyah_box[2] = xyah[2];
	xyah_box[3] = xyah[3];
	auto mc = this->kalman_filter.initiate(xyah_box);// 使用卡尔曼滤波器初始化状态
	this->mean = mc.first;// 目标状态均值
	this->covariance = mc.second;// 目标状态协方差

	static_tlwh();// 更新tlwh
	static_tlbr();// 更新tlbr

	this->tracklet_len = 0; // 跟踪长度重置
	this->state = TrackState::Tracked; // 状态设为跟踪中
	if (frame_id == 1)
	{
		this->is_activated = true; // 第一次激活
	}

	this->frame_id = frame_id; // 设置当前帧ID
	this->start_frame = frame_id; // 设置跟踪开始帧
}

// 重新激活一个失效的跟踪
void STrack::re_activate(STrack& new_track, int frame_id, bool new_id)
{
	// 将新的检测框tlwh转换为xyah
	vector<float> xyah = tlwh_to_xyah(new_track.tlwh);
	DETECTBOX xyah_box;
	xyah_box[0] = xyah[0];
	xyah_box[1] = xyah[1];
	xyah_box[2] = xyah[2];
	xyah_box[3] = xyah[3];

	// 使用卡尔曼滤波器更新当前状态
	auto mc = this->kalman_filter.update(this->mean, this->covariance, xyah_box);
	this->mean = mc.first; // 更新均值
	this->covariance = mc.second; // 更新协方差

	static_tlwh(); // 更新tlwh
	static_tlbr(); // 更新tlbr

	this->tracklet_len = 0; // 重置跟踪长度
	this->state = TrackState::Tracked; // 设置状态为跟踪中
	this->is_activated = true; // 标记为激活
	this->frame_id = frame_id; // 更新帧ID
	this->score = new_track.score; // 更新得分
	if (new_id)
	{
		this->track_id = STrack::next_id(this->class_id); // 生成新ID
	}
}

// 更新跟踪器状态
void STrack::update(STrack& new_track, int frame_id)
{
	this->frame_id = frame_id; // 更新帧ID
	this->tracklet_len++; // 增加跟踪长度

	// 将新检测框tlwh转换为xyah
	vector<float> xyah = tlwh_to_xyah(new_track.tlwh);
	DETECTBOX xyah_box;
	xyah_box[0] = xyah[0];
	xyah_box[1] = xyah[1];
	xyah_box[2] = xyah[2];
	xyah_box[3] = xyah[3];

	// 使用卡尔曼滤波器更新状态
	auto mc = this->kalman_filter.update(this->mean, this->covariance, xyah_box);
	this->mean = mc.first; // 更新均值
	this->covariance = mc.second; // 更新协方差

	static_tlwh(); // 更新tlwh
	static_tlbr(); // 更新tlbr

	this->state = TrackState::Tracked; // 设置为跟踪状态
	this->is_activated = true; // 标记为激活

	this->score = new_track.score; // 更新得分
}

// 更新目标的tlwh坐标
void STrack::static_tlwh()
{
	if (this->state == TrackState::New) // 如果是新跟踪
	{
		tlwh[0] = _tlwh[0];
		tlwh[1] = _tlwh[1];
		tlwh[2] = _tlwh[2];
		tlwh[3] = _tlwh[3];
		return;
	}

	// 使用均值来计算目标位置
	tlwh[0] = mean[0];
	tlwh[1] = mean[1];
	tlwh[2] = mean[2];
	tlwh[3] = mean[3];

	// 计算tlwh的宽度和高度
	tlwh[2] *= tlwh[3];
	tlwh[0] -= tlwh[2] / 2;
	tlwh[1] -= tlwh[3] / 2;
}

// 更新目标的tlbr坐标（左上角+右下角）
void STrack::static_tlbr()
{
	tlbr.clear();
	tlbr.assign(tlwh.begin(), tlwh.end()); // 将tlwh复制到tlbr
	tlbr[2] += tlbr[0]; // 更新右边界
	tlbr[3] += tlbr[1]; // 更新下边界
}

// 将tlwh转换为xyah（中心坐标+宽高比）
vector<float> STrack::tlwh_to_xyah(vector<float> tlwh_tmp)
{
	vector<float> tlwh_output = tlwh_tmp;
	tlwh_output[0] += tlwh_output[2] / 2; // 计算中心X
	tlwh_output[1] += tlwh_output[3] / 2; // 计算中心Y
	tlwh_output[2] /= tlwh_output[3]; // 计算宽高比
	return tlwh_output;
}

// 获取当前目标的xyah表示
vector<float> STrack::to_xyah()
{
	return tlwh_to_xyah(tlwh);
}

// 将tlbr转换为tlwh（左上角+右下角转换为宽高）
vector<float> STrack::tlbr_to_tlwh(vector<float>& tlbr)
{
	tlbr[2] -= tlbr[0]; // 计算宽度
	tlbr[3] -= tlbr[1]; // 计算高度
	return tlbr;
}

// 标记目标为丢失状态
void STrack::mark_lost()
{
	state = TrackState::Lost;
}

// 标记目标为移除状态
void STrack::mark_removed()
{
	state = TrackState::Removed;
}

// 生成新的唯一ID
int STrack::next_id(const int& cls_id)
{
	STrack::static_track_id_dict[cls_id] += 1;
	return STrack::static_track_id_dict[cls_id];
}

// 返回目标结束帧ID
int STrack::end_frame()
{
	return this->frame_id;
}

// 使用卡尔曼滤波器预测一组目标的状态
void STrack::multi_predict(vector<STrack*>& stracks, byte_kalman::KalmanFilter& kalman_filter)
{
	for (int i = 0; i < stracks.size(); ++i)
	{
		if (stracks[i]->state != TrackState::Tracked)
		{
			stracks[i]->mean[7] = 0; // 如果目标未被跟踪，将其速度置为0
		}
		kalman_filter.predict(stracks[i]->mean, stracks[i]->covariance); // 预测目标状态
		stracks[i]->static_tlwh(); // 更新目标位置
		stracks[i]->static_tlbr(); // 更新右下角坐标
	}
}
