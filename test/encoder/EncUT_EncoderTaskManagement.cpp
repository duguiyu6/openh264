#include <gtest/gtest.h>

#include "utils/DataGenerator.h"
#include "encoder_context.h"
#include "wels_task_management.h"

using namespace WelsEnc;


TEST (EncoderTaskManagement, CWelsTaskManageBase) {
  sWelsEncCtx sCtx;
  SWelsSvcCodingParam sWelsSvcCodingParam;

  sCtx.pSvcParam = &sWelsSvcCodingParam;
  sWelsSvcCodingParam.iMultipleThreadIdc = 4;
  sCtx.iMaxSliceCount = 35;
  IWelsTaskManage*  pTaskManage = IWelsTaskManage::CreateTaskManage (&sCtx, 1, false);
  ASSERT_TRUE (NULL != pTaskManage);

  delete pTaskManage;
}

TEST (EncoderTaskManagement, CWelsTaskManageParallel) {
  sWelsEncCtx sCtx;
  SWelsSvcCodingParam sWelsSvcCodingParam;

  sCtx.pSvcParam = &sWelsSvcCodingParam;
  sWelsSvcCodingParam.iMultipleThreadIdc = 4;
  sCtx.iMaxSliceCount = 35;
  IWelsTaskManage*  pTaskManage = IWelsTaskManage::CreateTaskManage (&sCtx, 1, true);
  ASSERT_TRUE (NULL != pTaskManage);

  delete pTaskManage;
}

TEST (EncoderTaskManagement, CWelsTaskManageMultiD) {
  sWelsEncCtx sCtx;
  SWelsSvcCodingParam sWelsSvcCodingParam;

  sCtx.pSvcParam = &sWelsSvcCodingParam;
  sWelsSvcCodingParam.iMultipleThreadIdc = 4;
  sWelsSvcCodingParam.sSpatialLayers[0].sSliceArgument.uiSliceNum = 35;
  sCtx.iMaxSliceCount = 35;

  IWelsTaskManage*  pTaskManage = IWelsTaskManage::CreateTaskManage (&sCtx, 4, true);
  ASSERT_TRUE (NULL != pTaskManage);

  delete pTaskManage;
}

// Each task manager has a thread pool of its own: the thread number follows its own
// iMultipleThreadIdc whatever the others use, and releasing one leaves the others working.
TEST (EncoderTaskManagement, CWelsTaskManageOwnThreadPool) {
  sWelsEncCtx sCtxA, sCtxB;
  SWelsSvcCodingParam sParamA, sParamB;

  sCtxA.pSvcParam = &sParamA;
  sParamA.iMultipleThreadIdc = 2;
  sCtxA.iMaxSliceCount = 35;
  sCtxB.pSvcParam = &sParamB;
  sParamB.iMultipleThreadIdc = 4;
  sCtxB.iMaxSliceCount = 35;

  IWelsTaskManage* pTaskManageA = IWelsTaskManage::CreateTaskManage (&sCtxA, 1, false);
  ASSERT_TRUE (NULL != pTaskManageA);
  IWelsTaskManage* pTaskManageB = IWelsTaskManage::CreateTaskManage (&sCtxB, 1, false);
  ASSERT_TRUE (NULL != pTaskManageB);

  EXPECT_EQ (2, pTaskManageA->GetThreadPoolThreadNum());
  EXPECT_EQ (4, pTaskManageB->GetThreadPoolThreadNum());

  delete pTaskManageA;
  EXPECT_EQ (4, pTaskManageB->GetThreadPoolThreadNum());

  sParamA.iMultipleThreadIdc = 3;
  pTaskManageA = IWelsTaskManage::CreateTaskManage (&sCtxA, 1, false);
  ASSERT_TRUE (NULL != pTaskManageA);
  EXPECT_EQ (3, pTaskManageA->GetThreadPoolThreadNum());
  EXPECT_EQ (4, pTaskManageB->GetThreadPoolThreadNum());

  delete pTaskManageB;
  delete pTaskManageA;
}
