//
// Created by dele on 2025/8/30.
//

#ifndef VIDEOPLAYER_MEDIA_PIPELINE_H
#define VIDEOPLAYER_MEDIA_PIPELINE_H

#include <vector>
#include <memory>
#include "pipeline/common.h"

// 媒体管线类
class MediaPipeline : public IPipeline {
public:
    // 添加节点到媒体管线
    void addNode(std::shared_ptr<INode> node) override;
    
    // 启动所有节点
    void start() override;
    
    // 停止所有节点
    void stop() override;

private:
    std::vector<std::shared_ptr<INode>> nodes;
};

#endif //VIDEOPLAYER_MEDIA_PIPELINE_H
