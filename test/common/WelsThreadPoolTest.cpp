#include "WelsThreadPoolTest.h"

#include <gtest/gtest.h>
#include <string.h>

#include <list>
#include <map>
#include <string>

#include "WelsTask.h"
#include "WelsThreadLib.h"
#include "WelsThreadPool.h"
#include "WelsThreadPoolTestUtil.h"
#include "typedefs.h"

#define  TEST_TASK_NUM  30

uint32_t CSimpleTask::id = 0;

WELS_THREAD_ROUTINE_TYPE OneCallingFunc(void *) {
  CThreadPoolTest cThreadPoolTest;
  CSimpleTask* aTasks[TEST_TASK_NUM];
  CWelsThreadPool* pThreadPool = (CWelsThreadPool::AddReference());
  if (pThreadPool == NULL)
    return 0;

  int32_t  i;
  for (i = 0; i < TEST_TASK_NUM; i++) {
    aTasks[i] = new CSimpleTask (&cThreadPoolTest);
  }

  for (i = 0; i < TEST_TASK_NUM; i++) {
    pThreadPool->QueueTask (aTasks[i]);
  }

  while (cThreadPoolTest.GetTaskCount() < TEST_TASK_NUM) {
    WelsSleep (1);
  }

  for (i = 0; i < TEST_TASK_NUM; i++) {
    delete aTasks[i];
  }
  pThreadPool->RemoveInstance();

  return 0;
}


TEST (CThreadPoolTest, CThreadPoolTest) {
  OneCallingFunc(NULL);

  int iRet = CWelsThreadPool::SetThreadNum (8);
  EXPECT_EQ (0, iRet);
  EXPECT_FALSE (CWelsThreadPool::IsReferenced());

  CWelsThreadPool* pThreadPool = (CWelsThreadPool::AddReference());
  ASSERT_TRUE (pThreadPool != NULL);

  EXPECT_TRUE (pThreadPool->IsReferenced());

  EXPECT_EQ (8, pThreadPool->GetThreadNum());

  iRet = CWelsThreadPool::SetThreadNum (4);
  EXPECT_TRUE (0 != iRet);
  EXPECT_EQ (8, pThreadPool->GetThreadNum());

  pThreadPool->RemoveInstance();

  iRet = CWelsThreadPool::SetThreadNum (4);
  EXPECT_EQ (0, iRet);

  pThreadPool = (CWelsThreadPool::AddReference());
  EXPECT_TRUE (pThreadPool->IsReferenced());
  EXPECT_EQ (4, pThreadPool->GetThreadNum());
  pThreadPool->RemoveInstance();

  EXPECT_FALSE (CWelsThreadPool::IsReferenced());
}


TEST (CThreadPoolTest, CThreadPoolTestMulti) {
  int iCallingNum = 10;
  WELS_THREAD_HANDLE mThreadID[30];
  int i = 0;
  WELS_THREAD_ERROR_CODE rc;
  for (i = 0; i < iCallingNum; i++) {
    rc = WelsThreadCreate (& (mThreadID[i]), OneCallingFunc, NULL, 0);
    ASSERT_TRUE (rc == WELS_THREAD_ERROR_OK);
    WelsSleep (1);
  }
  for (i = iCallingNum; i < iCallingNum * 2; i++) {
    rc = WelsThreadCreate (& (mThreadID[i]), OneCallingFunc, NULL, 0);
    ASSERT_TRUE (rc == WELS_THREAD_ERROR_OK);
    WelsSleep (1);
    WelsThreadJoin (mThreadID[i]);
  }
  for (i = 0; i < iCallingNum; i++) {
    WelsThreadJoin (mThreadID[i]);
  }
  for (i = iCallingNum * 2; i < iCallingNum * 3; i++) {
    rc = WelsThreadCreate (& (mThreadID[i]), OneCallingFunc, NULL, 0);
    ASSERT_TRUE (rc == WELS_THREAD_ERROR_OK);
    WelsSleep (1);
    WelsThreadJoin (mThreadID[i]);
  }

  EXPECT_FALSE (CWelsThreadPool::IsReferenced());
}

// A pool made by CreateInstance() belongs to its creator: each has its own thread number,
// and releasing it leaves the shared pool and the other pools alone.
TEST (CThreadPoolTest, CThreadPoolTestOwnedInstance) {
  EXPECT_EQ (0, CWelsThreadPool::SetThreadNum (8));
  CWelsThreadPool* pShared = CWelsThreadPool::AddReference();
  ASSERT_TRUE (pShared != NULL);

  CWelsThreadPool* pPoolA = CWelsThreadPool::CreateInstance (2);
  CWelsThreadPool* pPoolB = CWelsThreadPool::CreateInstance (3);
  CWelsThreadPool* pPoolC = CWelsThreadPool::CreateInstance (0);
  ASSERT_TRUE (pPoolA != NULL);
  ASSERT_TRUE (pPoolB != NULL);
  ASSERT_TRUE (pPoolC != NULL);
  EXPECT_TRUE (pPoolA != pPoolB);
  EXPECT_TRUE (pPoolA != pShared);
  EXPECT_EQ (2, pPoolA->GetThreadNum());
  EXPECT_EQ (3, pPoolB->GetThreadNum());
  EXPECT_EQ (1, pPoolC->GetThreadNum());
  EXPECT_EQ (8, pShared->GetThreadNum());

  CWelsThreadPool* aPools[3] = { pPoolA, pPoolB, pShared };
  CThreadPoolTest aSinks[3];
  CSimpleTask* aTasks[3][TEST_TASK_NUM];
  int32_t i, j;
  for (j = 0; j < 3; j++) {
    for (i = 0; i < TEST_TASK_NUM; i++) {
      aTasks[j][i] = new CSimpleTask (&aSinks[j]);
    }
  }
  for (i = 0; i < TEST_TASK_NUM; i++) {
    for (j = 0; j < 3; j++) {
      aPools[j]->QueueTask (aTasks[j][i]);
    }
  }
  for (j = 0; j < 3; j++) {
    while (aSinks[j].GetTaskCount() < TEST_TASK_NUM) {
      WelsSleep (1);
    }
  }

  pPoolA->RemoveInstance();
  pPoolC->RemoveInstance();
  EXPECT_TRUE (CWelsThreadPool::IsReferenced());
  EXPECT_EQ (3, pPoolB->GetThreadNum());
  EXPECT_EQ (8, pShared->GetThreadNum());

  pShared->RemoveInstance();
  EXPECT_FALSE (CWelsThreadPool::IsReferenced());
  EXPECT_EQ (3, pPoolB->GetThreadNum());
  pPoolB->RemoveInstance();

  for (j = 0; j < 3; j++) {
    for (i = 0; i < TEST_TASK_NUM; i++) {
      delete aTasks[j][i];
    }
  }
}

class CThreadPoolTestFixture : public ::testing::Test {
 protected:
  virtual void SetUp() { WelsThreadPoolTestUtil::SetupSignalHandler(); }

  virtual void TearDown() {
    WelsThreadPoolTestUtil::RemoveThreadLimit();
    WelsThreadPoolTestUtil::RestoreSignalHandler();
  }
};

TEST_F(CThreadPoolTestFixture, PartialInitLeakUAF) {
  WelsThreadPoolTestUtil::SThreadLimitResult sLimit =
      WelsThreadPoolTestUtil::FindSingleThreadLimit();
  if (!sLimit.bSupported) {
    printf("Thread limit manipulation is not supported, skipping test.\n");
    return;
  }

  WelsThreadPoolTestUtil::CThreadLimitGuard cLimitGuard;

  ASSERT_TRUE(WelsThreadPoolTestUtil::SetThreadLimit(sLimit.uiLimit));

  // Request 2 threads: the first worker thread (i = 0) succeeds, while
  // attempting to create the second (i = 1) fails due to our 1-thread limit,
  // triggering a controlled partial initialization failure.
  CWelsThreadPool::SetThreadNum(2);
  CWelsThreadPool* pPool = CWelsThreadPool::AddReference();
  if (pPool != NULL) {
    pPool->RemoveInstance();
    GTEST_SKIP() << "Thread limit did not force partial initialization failure in this environment.";
  }
  EXPECT_EQ(NULL, pPool);

  // Restore old rlimit immediately so we can create threads/signals normally.
  WelsThreadPoolTestUtil::RemoveThreadLimit();

  WelsThreadPoolTestUtil::SendSignalToOtherThreads();
}
