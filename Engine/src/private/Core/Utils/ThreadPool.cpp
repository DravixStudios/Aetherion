#include "Core/Utils/ThreadPool.h"

ThreadPool::ThreadPool(uint32_t nNumThreads)
{
  for (uint32_t i = 0; i < nNumThreads; ++i)
  {
    m_workers.emplace_back(
        [this]
        {
          while (true)
          {
            std::function<void()> task;

            {
              std::unique_lock<std::mutex> lock(m_queueMutex);

              m_condition.wait(lock,
                                     [this]
                                     {
                                       return m_stop ||
                                              !m_tasks.empty();
                                     });

              if (m_stop && m_tasks.empty())
              {
                return;
              }

              task = std::move(m_tasks.front());
              m_tasks.pop();
            }

            task();

            {
              m_activeTasks--;
            }

            m_doneCondition.notify_all();
          }
        });
  }
}

ThreadPool::~ThreadPool()
{
  {
    std::unique_lock<std::mutex> lock(m_queueMutex);
    m_stop = true;
  }

  m_condition.notify_all();

  for (std::thread &worker : m_workers)
  {
    if (worker.joinable())
      worker.join();
  }
}

/**
 * Wait for all tasks to complete
 */
void ThreadPool::WaitAll()
{
  std::unique_lock<std::mutex> lock(m_queueMutex);
  m_doneCondition.wait(lock,
                             [this]
                             {
                               return m_tasks.empty() &&
                                      m_activeTasks == 0;
                             });
}