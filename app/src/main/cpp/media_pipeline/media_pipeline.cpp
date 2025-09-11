#include "media_pipeline.h"

// 添加节点到媒体管线
void MediaPipeline::addNode(std::shared_ptr<INode> node) {
    nodes.push_back(std::move(node));
}

// 启动所有节点
void MediaPipeline::start() {
    for (auto &node : nodes) {
        node->start();
    }
}

// 停止所有节点
void MediaPipeline::stop() {
    for (auto &node : nodes) {
        node->stop();
    }
}