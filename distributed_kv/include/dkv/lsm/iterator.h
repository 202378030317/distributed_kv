#pragma once

#include <functional>
#include <map>
#include <memory>
#include <queue>
#include <string>
#include <vector>

namespace dkv {
  class SsTable;
  struct KeyValue {
    std::string key;
    std::string value;
  // true：表示这个 key 已被删除，合并时应该跳过，不返回给用户
    bool deleted{false};
  };
  // MergeSource 抽象基类
  struct MergeSource {
    virtual ~MergeSource() = default;
    virtual void SeekToFirst() = 0;        // 跳到第一个元素
    virtual bool Valid() const = 0;        // 当前位置是否有效
    virtual KeyValue Current() const = 0;  // 获取当前元素
    virtual void Next() = 0;               // 移到下一个元素
  };
  // 迭代器模式的标准接口，用于实现类：
  // MemTableSource：遍历内存中的 MemTable
  // SSTableSource：遍历磁盘上的 SSTable 文件
  
  class MergeIterator {
   public:
  // SourceFactory：创建数据源的工厂函数
    using SourceFactory = std::function<std::unique_ptr<MergeSource>()>;
  
    void AddSource(SourceFactory factory);// 添加一个数据源
    void SeekToFirst();
    bool Valid() const;
    const KeyValue& Current() const;
    void Next();
  
   private:
  // 优先队列中的元素，按 key 升序排列
    struct HeapEntry {
      KeyValue kv;
      int source_index{0};// 来自哪个数据源
      bool operator>(const HeapEntry& o) const { return kv.key > o.kv.key; }
    };
  
    void PushIfValid(int source_index);
  
    std::vector<SourceFactory> factories_;              // 工厂函数列表
    std::vector<std::unique_ptr<MergeSource>> sources_; // 实际数据源列表
    std::priority_queue<HeapEntry, ..., std::greater<>> heap_; // 最小堆
    KeyValue current_;   // 当前元素
    bool valid_{false};  // 是否有效
  };
  // 快速创建 MemTable 和 SSTable 的数据源工厂
  MergeIterator::SourceFactory MakeMemTableSourceFactory(std::map<std::string, std::string> data,
                                                         std::map<std::string, bool> tombstones = {});
  MergeIterator::SourceFactory MakeSstSourceFactory(std::shared_ptr<SsTable> table);
} 
