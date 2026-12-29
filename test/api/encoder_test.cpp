#include <vector>
#include <gtest/gtest.h>
#include "utils/HashFunctions.h"
#include "BaseEncoderTest.h"
#include "utils/BufferedData.h"
#include <string>
#include <cstdlib>
#include <cmath>

static void GeneratePattern(uint8_t* yBuf, int yStride, uint8_t* uBuf, int uStride, uint8_t* vBuf, int vStride, int width, int height) {
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      if (x < yStride) {
        yBuf[y * yStride + x] = (x * 4 + y * 4) % 256;
      }
    }
  }
  for (int y = 0; y < (height >> 1); ++y) {
    for (int x = 0; x < (width >> 1); ++x) {
      if (x < uStride) {
        uBuf[y * uStride + x] = (x * 8) % 256;
      }
      if (x < vStride) {
        vBuf[y * vStride + x] = (y * 8) % 256;
      }
    }
  }
}

static double CalculatePlanePsnr(const uint8_t* ref, int refStride, const uint8_t* test, int testStride, int width, int height) {
  double mse = 0;
  int compareWidth = std::min(width, std::min(refStride, testStride));
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < compareWidth; ++x) {
      double diff = ref[y * refStride + x] - test[y * testStride + x];
      mse += diff * diff;
    }
  }
  mse /= (compareWidth * height);
  if (mse == 0) return 99.0;
  return 10.0 * log10((255.0 * 255.0) / mse);
}

static void UpdateHashFromFrame (const SFrameBSInfo& info, SHA1Context* ctx) {
  for (int i = 0; i < info.iLayerNum; ++i) {
    const SLayerBSInfo& layerInfo = info.sLayerInfo[i];
    int layerSize = 0;
    for (int j = 0; j < layerInfo.iNalCount; ++j) {
      layerSize += layerInfo.pNalLengthInByte[j];
    }
    SHA1Input (ctx, layerInfo.pBsBuf, layerSize);
  }
}

class EncoderInitTest : public ::testing::Test, public BaseEncoderTest {
 public:
  virtual void SetUp() {
    BaseEncoderTest::SetUp();
  }
  virtual void TearDown() {
    BaseEncoderTest::TearDown();
  }
};

TEST_F (EncoderInitTest, JustInit) {}

struct EncodeFileParam {
  const char* pkcFileName;
  const char* pkcHashStr[2];
  EUsageType eUsageType;
  int iWidth;
  int iHeight;
  float fFrameRate;
  SliceModeEnum eSliceMode;
  bool bDenoise;
  int  iLayerNum;
  bool bLossless;
  bool bEnableLtr;
  bool bCabac;
// unsigned short iMultipleThreadIdc;
};

void EncFileParamToParamExt (EncodeFileParam* pEncFileParam, SEncParamExt* pEnxParamExt) {
  ASSERT_TRUE (NULL != pEncFileParam && NULL != pEnxParamExt);
  pEnxParamExt->iUsageType       = pEncFileParam->eUsageType;
  pEnxParamExt->iPicWidth        = pEncFileParam->iWidth;
  pEnxParamExt->iPicHeight       = pEncFileParam->iHeight;
  pEnxParamExt->fMaxFrameRate    = pEncFileParam->fFrameRate;
  pEnxParamExt->iSpatialLayerNum = pEncFileParam->iLayerNum;

  pEnxParamExt->bEnableDenoise   = pEncFileParam->bDenoise;
  pEnxParamExt->bIsLosslessLink  = pEncFileParam->bLossless;
  pEnxParamExt->bEnableLongTermReference = pEncFileParam->bEnableLtr;
  pEnxParamExt->iEntropyCodingModeFlag   = pEncFileParam->bCabac ? 1 : 0;

  for (int i = 0; i < pEnxParamExt->iSpatialLayerNum; i++) {
    pEnxParamExt->sSpatialLayers[i].sSliceArgument.uiSliceMode = pEncFileParam->eSliceMode;
  }

}

class EncoderOutputTest : public ::testing::WithParamInterface<EncodeFileParam>,
  public EncoderInitTest , public BaseEncoderTest::Callback {
 public:
  virtual void SetUp() {
    EncoderInitTest::SetUp();
    if (HasFatalFailure()) {
      return;
    }
    SHA1Reset (&ctx_);
  }
  virtual void onEncodeFrame (const SFrameBSInfo& frameInfo) {
    UpdateHashFromFrame (frameInfo, &ctx_);
  }

 protected:
  SHA1Context ctx_;
};


TEST_P (EncoderOutputTest, CompareOutput) {
  EncodeFileParam p = GetParam();
  SEncParamExt EnxParamExt;

  EncFileParamToParamExt (&p, &EnxParamExt);

#if defined(ANDROID_NDK)
  std::string filename = std::string ("/sdcard/") + p.pkcFileName;
  EncodeFile (p.pkcFileName, &EnxParamExt, this);
#else
  EncodeFile (p.pkcFileName, &EnxParamExt, this);
#endif
  //will remove this after screen content algorithms are ready,
  //because the bitstream output will vary when the different algorithms are added.
  unsigned char digest[SHA_DIGEST_LENGTH];
  SHA1Result (&ctx_, digest);
  if (!HasFatalFailure()) {
    CompareHashAnyOf (digest, p.pkcHashStr, sizeof p.pkcHashStr / sizeof *p.pkcHashStr);
  }
}
static const EncodeFileParam kFileParamArray[] = {
  {
    "res/CiscoVT2people_320x192_12fps.yuv",
    {"79afc9368c56a63dacebbed595389891d5e5a27a"}, CAMERA_VIDEO_REAL_TIME, 320, 192, 12.0f, SM_SINGLE_SLICE, false, 1, false, false, false
  },
  {
    "res/CiscoVT2people_160x96_6fps.yuv",
    {"08ade1853e4e49d50be675393780e75519586143"}, CAMERA_VIDEO_REAL_TIME, 160, 96, 6.0f, SM_SINGLE_SLICE, false, 1, false, false, false
  },
  {
    "res/Static_152_100.yuv",
    {"e60f12e3c24500d4306d812b0811d3c21855dd1c"}, CAMERA_VIDEO_REAL_TIME, 152, 100, 6.0f, SM_SINGLE_SLICE, false, 1, false, false, false
  },
  {
    "res/CiscoVT2people_320x192_12fps.yuv",
    {"47e35c5fc283e0c52e5e4bf16abf7ed84944b237"}, CAMERA_VIDEO_REAL_TIME, 320, 192, 12.0f, SM_RASTER_SLICE, false, 1, false, false, false // One slice per MB row
  },
  {
    "res/CiscoVT2people_320x192_12fps.yuv",
    {"91fe032017cabcb2ebe7491765251e2e0516b121"}, CAMERA_VIDEO_REAL_TIME, 320, 192, 12.0f, SM_SINGLE_SLICE, true, 1, false, false, false
  },
  {
    "res/CiscoVT2people_320x192_12fps.yuv",
    // Allow for different output depending on whether averaging is done
    // vertically or horizontally first when downsampling.
    { "d482a45a4e027cd2d400a2a9a337ac92bc1d5cf2", "54ac693f41e9c504d803ba5640a42df4725576b5" },
    CAMERA_VIDEO_REAL_TIME, 320, 192, 12.0f, SM_SINGLE_SLICE, false, 2, false, false, false
  },
  {
    "res/Cisco_Absolute_Power_1280x720_30fps.yuv",
    {"970bdc87f0600231a084bc8c9a29c3bac5073e67"}, CAMERA_VIDEO_REAL_TIME, 1280, 720, 30.0f, SM_SIZELIMITED_SLICE, false, 1, false, false, false
  },
  {
    "res/Cisco_Absolute_Power_1280x720_30fps.yuv",
    // Allow for different output depending on whether averaging is done
    // vertically or horizontally first when downsampling.
    { "2936a0cc40dcd965591ed51f4a76c90bfb8ccfd9", "7566328915e83e453d1a8f8b73feb8ab42932129" },
    CAMERA_VIDEO_REAL_TIME, 1280, 720, 30.0f, SM_SINGLE_SLICE, false, 4, false, false, false
  },

  // the following values may be adjusted for times since we start tuning the strategy
  {
    "res/CiscoVT2people_320x192_12fps.yuv",
    {"815554585e5813b23090f41d2e954a66ac878f51"}, SCREEN_CONTENT_REAL_TIME, 320, 192, 12.0f, SM_SINGLE_SLICE, false, 1, false, false, false
  },
  {
    "res/CiscoVT2people_160x96_6fps.yuv",
    {"2f445b305d2691b12f9ca7d6f10bf8a2f414c60a"}, SCREEN_CONTENT_REAL_TIME, 160, 96, 6.0f, SM_SINGLE_SLICE, false, 1, false, false, false
  },
  {
    "res/Static_152_100.yuv",
    {"e77a5b0ffb48753556e617544616fb06a049e9be"}, SCREEN_CONTENT_REAL_TIME, 152, 100, 6.0f, SM_SINGLE_SLICE, false, 1, false, false, false
  },
  {
    "res/Cisco_Absolute_Power_1280x720_30fps.yuv",
    {"8d9c775be470bbea6b1e389e03d1397c6e45da79"}, SCREEN_CONTENT_REAL_TIME, 1280, 720, 30.0f, SM_SIZELIMITED_SLICE, false, 1, false, false, false
  },
  //for different strategy
  {
    "res/Cisco_Absolute_Power_1280x720_30fps.yuv",
    {"9eebba4608aa5472244bd7ac2939e251873cf07a"}, SCREEN_CONTENT_REAL_TIME, 1280, 720, 30.0f, SM_SIZELIMITED_SLICE, false, 1, true, true, false
  },
  {
    "res/CiscoVT2people_320x192_12fps.yuv",
    {"6f1aee1fc33911b73becdae205f9c18d95b8c90a"}, CAMERA_VIDEO_REAL_TIME, 320, 192, 12.0f, SM_SINGLE_SLICE, false, 1, false, false, true //turn on cabac
  },

  {
    "res/Cisco_Absolute_Power_1280x720_30fps.yuv",
    {"1bb3ba0fe10e79d74cec8f71fa3cf61142c88978"}, CAMERA_VIDEO_REAL_TIME, 1280, 720, 30.0f, SM_SIZELIMITED_SLICE, false, 1, false, false, true
  },

  {
    "res/Cisco_Absolute_Power_1280x720_30fps.yuv",
    {"0b54fa24e19f03fea000f222f390c95edc242448"}, CAMERA_VIDEO_REAL_TIME, 1280, 720, 30.0f, SM_FIXEDSLCNUM_SLICE, false, 1, false, false, true
  },

};

INSTANTIATE_TEST_SUITE_P (EncodeFile, EncoderOutputTest,
                          ::testing::ValuesIn (kFileParamArray));

class RandomInputStream : public InputStream {
 public:
  RandomInputStream(int max_frames) : max_frames_(max_frames), count_(0) {
    srand(12345);
  }
  virtual int read (void* ptr, size_t len) {
    if (count_ >= max_frames_) {
      return 0;
    }
    unsigned char* p = (unsigned char*)ptr;
    for (size_t i = 0; i < len; ++i) {
      p[i] = rand() % 256;
    }
    count_++;
    return static_cast<int>(len);
  }
 private:
  int max_frames_;
  int count_;
};

// This test uses random noise input and a very low QP to intentionally create
// poor compression (less than 1:1 ratio). This produces very large slices
// and tests the encoder's ability to handle inflated buffers correctly without
// insufficient memory errors.
TEST_F(EncoderInitTest, VeryLargeSlices) {
  SEncParamExt param;
  encoder_->GetDefaultParams(&param);
  
  param.iUsageType = CAMERA_VIDEO_REAL_TIME;
  param.iPicWidth = 1280;
  param.iPicHeight = 720;
  param.fMaxFrameRate = 30.0f;
  param.iSpatialLayerNum = 1;
  param.iMultipleThreadIdc = 4;
  param.iRCMode = RC_OFF_MODE;
  
  param.sSpatialLayers[0].iVideoWidth = param.iPicWidth;
  param.sSpatialLayers[0].iVideoHeight = param.iPicHeight;
  param.sSpatialLayers[0].fFrameRate = param.fMaxFrameRate;
  param.sSpatialLayers[0].sSliceArgument.uiSliceMode = SM_FIXEDSLCNUM_SLICE;
  param.sSpatialLayers[0].sSliceArgument.uiSliceNum = 4;
  param.sSpatialLayers[0].iDLayerQp = 12;
  param.iMinQp = 0;
  param.iMaxQp = 51;

  int rv = encoder_->InitializeExt(&param);
  ASSERT_EQ(0, rv);

  RandomInputStream stream(1);
  
  int frameSize = param.iPicWidth * param.iPicHeight * 3 / 2;
  BufferedData buf;
  buf.SetLength(frameSize);
  ASSERT_EQ(buf.Length(), (size_t)frameSize);

  SFrameBSInfo info;
  memset(&info, 0, sizeof(SFrameBSInfo));

  SSourcePicture pic;
  memset(&pic, 0, sizeof(SSourcePicture));
  pic.iPicWidth = param.iPicWidth;
  pic.iPicHeight = param.iPicHeight;
  pic.iColorFormat = videoFormatI420;
  pic.iStride[0] = pic.iPicWidth;
  pic.iStride[1] = pic.iStride[2] = pic.iPicWidth >> 1;
  pic.pData[0] = buf.data();
  pic.pData[1] = pic.pData[0] + param.iPicWidth * param.iPicHeight;
  pic.pData[2] = pic.pData[1] + (param.iPicWidth * param.iPicHeight >> 2);

  while (stream.read(buf.data(), frameSize) == frameSize) {
    rv = encoder_->EncodeFrame(&pic, &info);
    ASSERT_EQ(0, rv);
  }
}

// This test verifies that the encoder correctly handles screen content
// sequences with large vertical scrolling motion vectors. It ensures that
// motion vector difference table indexing remains within allocated bounds when
// scroll detection predicts large vertical displacements at high quantization
// parameters.
TEST_F(EncoderInitTest, ScreenContentScrollMotionVectorBounds) {
  SEncParamExt param;
  encoder_->GetDefaultParams(&param);

  param.iUsageType = SCREEN_CONTENT_REAL_TIME;
  param.iPicWidth = 640;
  param.iPicHeight = 1800;
  param.fMaxFrameRate = 30.0f;
  param.iSpatialLayerNum = 1;
  param.iRCMode = RC_OFF_MODE;

  param.sSpatialLayers[0].iVideoWidth = param.iPicWidth;
  param.sSpatialLayers[0].iVideoHeight = param.iPicHeight;
  param.sSpatialLayers[0].fFrameRate = param.fMaxFrameRate;
  param.sSpatialLayers[0].sSliceArgument.uiSliceMode = SM_SINGLE_SLICE;
  param.sSpatialLayers[0].iDLayerQp = 51;
  param.iMinQp = 51;
  param.iMaxQp = 51;

  int rv = encoder_->InitializeExt(&param);
  ASSERT_EQ(0, rv);

  SFrameBSInfo info;
  memset(&info, 0, sizeof(SFrameBSInfo));

  int width = param.iPicWidth;
  int height = param.iPicHeight;
  int frameSize = width * height * 3 / 2;
  std::vector<uint8_t> frame0(frameSize, 128);
  std::vector<uint8_t> frame1(frameSize, 128);

  // Fill frame0 luma with pseudo-random patterns to ensure CheckLine qualifies
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      frame0[y * width + x] =
          static_cast<uint8_t>((x * 29 + y * 43 + 17) % 251);
    }
  }

  // Frame 1: shift vertically by -512 pixels (content moving downward by 512)
  int scroll_mv = -512;
  for (int y = 0; y < height; ++y) {
    if (y + scroll_mv >= 0 && y + scroll_mv < height) {
      memcpy(&frame1[y * width], &frame0[(y + scroll_mv) * width], width);
    } else {
      for (int x = 0; x < width; ++x) {
        frame1[y * width + x] =
            static_cast<uint8_t>((x * 53 + y * 71 + 101) & 0xFF);
      }
    }
  }

  // Modify macroblock (1, 32) at pixel rows 512..527 and cols 16..31 in frame1.
  // MB(0, 32) will be skipped by scroll detection with MV -2048.
  // MB(1, 32) cannot be skipped due to this modification, forcing it into
  // motion estimation where it uses MB(0, 32)'s scrolled MV as a predictor
  // during vertical full search.
  for (int y = 512; y < 528; ++y) {
    for (int x = 16; x < 32; ++x) {
      frame1[y * width + x] ^= 0xFF;
    }
  }

  SSourcePicture pic;
  memset(&pic, 0, sizeof(SSourcePicture));
  pic.iPicWidth = width;
  pic.iPicHeight = height;
  pic.iColorFormat = videoFormatI420;
  pic.iStride[0] = width;
  pic.iStride[1] = pic.iStride[2] = width >> 1;
  pic.pData[0] = frame0.data();
  pic.pData[1] = frame0.data() + width * height;
  pic.pData[2] = pic.pData[1] + (width * height >> 2);

  // Encode Frame 0 (Base pattern)
  rv = encoder_->EncodeFrame(&pic, &info);
  ASSERT_EQ(0, rv);
  pic.uiTimeStamp += 33;

  // Encode Frame 1 (Scrolled pattern with modified MB)
  pic.pData[0] = frame1.data();
  pic.pData[1] = frame1.data() + width * height;
  pic.pData[2] = pic.pData[1] + (width * height >> 2);
  rv = encoder_->EncodeFrame(&pic, &info);
  ASSERT_EQ(0, rv);
}

// This test verifies dynamic slice adjustment when encoding frames with extreme
// aspect ratios (very wide resolution) in RC_OFF_MODE using multiple
// slices/threads. It ensures that macroblocks are correctly distributed across
// slices without producing negative slice limits or invalid memory access when
// slice encoding speeds vary.
TEST_F(EncoderInitTest, DynamicAdjustSlicingExtremeAspectRatio) {
  SEncParamExt param;
  encoder_->GetDefaultParams(&param);

  param.iUsageType = CAMERA_VIDEO_REAL_TIME;
  // Extreme wide aspect ratio: frame height is only 2 macroblock rows (32
  // pixels), which tests slicing behavior when row-based heuristics exceed
  // frame dimensions.
  param.iPicWidth = 32752;
  param.iPicHeight = 32;
  param.fMaxFrameRate = 30.0f;
  param.iSpatialLayerNum = 1;
  param.iMultipleThreadIdc = 4;
  param.iRCMode = RC_OFF_MODE;
  // Enable load balancing and high complexity mode to trigger dynamic slice
  // adjustments.
  param.bUseLoadBalancing = true;
  param.iComplexityMode = HIGH_COMPLEXITY;
  param.iMinQp = 0;
  param.iMaxQp = 51;

  param.sSpatialLayers[0].iVideoWidth = param.iPicWidth;
  param.sSpatialLayers[0].iVideoHeight = param.iPicHeight;
  param.sSpatialLayers[0].fFrameRate = param.fMaxFrameRate;
  param.sSpatialLayers[0].sSliceArgument.uiSliceMode = SM_FIXEDSLCNUM_SLICE;
  param.sSpatialLayers[0].sSliceArgument.uiSliceNum = 4;
  param.sSpatialLayers[0].iDLayerQp = 24;

  int rv = encoder_->InitializeExt(&param);
  ASSERT_EQ(0, rv);

  int frameSize = param.iPicWidth * param.iPicHeight * 3 / 2;
  BufferedData buf;
  buf.SetLength(frameSize);
  ASSERT_EQ(buf.Length(), (size_t)frameSize);

  SFrameBSInfo info;
  memset(&info, 0, sizeof(SFrameBSInfo));

  SSourcePicture pic;
  memset(&pic, 0, sizeof(SSourcePicture));
  pic.iPicWidth = param.iPicWidth;
  pic.iPicHeight = param.iPicHeight;
  pic.iColorFormat = videoFormatI420;
  pic.iStride[0] = pic.iPicWidth;
  pic.iStride[1] = pic.iStride[2] = pic.iPicWidth >> 1;
  pic.pData[0] = buf.data();
  pic.pData[1] = pic.pData[0] + param.iPicWidth * param.iPicHeight;
  pic.pData[2] = pic.pData[1] + (param.iPicWidth * param.iPicHeight >> 2);

  for (int i = 0; i < 10; i++) {
    // Generate varying random noise in Slices 1..3 while keeping Slice 0
    // completely flat (zeros). This creates a significant encoding speed
    // differential, causing the encoder to assign a larger proportion of
    // macroblocks to Slice 0 during dynamic load balancing.
    for (int idx = 0; idx < frameSize; idx++) {
      buf.data()[idx] = rand() % 256;
    }
    for (int y = 0; y < 16; y++) {
      memset(pic.pData[0] + y * pic.iStride[0], 0, 16368);
    }
    for (int y = 0; y < 8; y++) {
      memset(pic.pData[1] + y * pic.iStride[1], 0, 8184);
      memset(pic.pData[2] + y * pic.iStride[2], 0, 8184);
    }
    rv = encoder_->EncodeFrame(&pic, &info);
    ASSERT_EQ(0, rv);
  }
}

// This test verifies that the encoder correctly handles frames with distinct,
// asymmetric strides for the U and V chroma planes (e.g., when U stride is much
// larger than V stride, or vice versa). It ensures that memory copy routines
// advance each chroma plane pointer by its own stride without invalid memory
// access.
TEST_F(EncoderInitTest, CustomChromaPlaneStrides) {
  SEncParamExt param;
  encoder_->GetDefaultParams(&param);

  param.iUsageType = CAMERA_VIDEO_REAL_TIME;
  param.iPicWidth = 64;
  param.iPicHeight = 64;
  param.fMaxFrameRate = 30.0f;
  param.iSpatialLayerNum = 1;
  param.iRCMode = RC_OFF_MODE;

  param.sSpatialLayers[0].iVideoWidth = param.iPicWidth;
  param.sSpatialLayers[0].iVideoHeight = param.iPicHeight;
  param.sSpatialLayers[0].fFrameRate = param.fMaxFrameRate;
  param.sSpatialLayers[0].sSliceArgument.uiSliceMode = SM_SINGLE_SLICE;
  param.sSpatialLayers[0].iDLayerQp = 0;

  int rv = encoder_->InitializeExt(&param);
  ASSERT_EQ(0, rv);

  // Initialize a decoder to verify correctness of the output
  ISVCDecoder* decoder = nullptr;
  rv = WelsCreateDecoder(&decoder);
  ASSERT_EQ(0, rv);
  ASSERT_TRUE(decoder != nullptr);

  SDecodingParam decParam;
  memset(&decParam, 0, sizeof(SDecodingParam));
  decParam.uiTargetDqLayer = UCHAR_MAX;
  decParam.eEcActiveIdc = ERROR_CON_SLICE_COPY;
  decParam.sVideoProperty.eVideoBsType = VIDEO_BITSTREAM_DEFAULT;

  rv = decoder->Initialize(&decParam);
  ASSERT_EQ(0, rv);

  SFrameBSInfo info;
  memset(&info, 0, sizeof(SFrameBSInfo));

  // Configure distinct strides: U stride is much larger than V stride.
  int strideY = 64;
  int strideU = 4096;
  int strideV = 32;

  // Generate a distinct pattern
  std::vector<uint8_t> bufY(strideY * param.iPicHeight);
  std::vector<uint8_t> bufU(strideU * (param.iPicHeight >> 1));
  std::vector<uint8_t> bufV(strideV * (param.iPicHeight >> 1));
  GeneratePattern(bufY.data(), strideY, bufU.data(), strideU, bufV.data(), strideV, param.iPicWidth, param.iPicHeight);

  SSourcePicture pic;
  memset(&pic, 0, sizeof(SSourcePicture));
  pic.iPicWidth = param.iPicWidth;
  pic.iPicHeight = param.iPicHeight;
  pic.iColorFormat = videoFormatI420;
  pic.iStride[0] = strideY;
  pic.iStride[1] = strideU;
  pic.iStride[2] = strideV;
  pic.pData[0] = bufY.data();
  pic.pData[1] = bufU.data();
  pic.pData[2] = bufV.data();

  rv = encoder_->EncodeFrame(&pic, &info);
  ASSERT_EQ(0, rv);

  // Calculate total bitstream size
  int len = 0;
  for (int i = 0; i < info.iLayerNum; ++i) {
    const SLayerBSInfo& layerInfo = info.sLayerInfo[i];
    for (int j = 0; j < layerInfo.iNalCount; ++j) {
      len += layerInfo.pNalLengthInByte[j];
    }
  }
  ASSERT_GT(len, 0);

  // Decode the encoded frame
  unsigned char* pData[3] = {nullptr};
  SBufferInfo dstBufInfo;
  memset(&dstBufInfo, 0, sizeof(SBufferInfo));

  rv = decoder->DecodeFrame2(info.sLayerInfo[0].pBsBuf, len, pData, &dstBufInfo);
  ASSERT_EQ(0, rv);

  if (dstBufInfo.iBufferStatus == 0) {
    rv = decoder->DecodeFrame2(nullptr, 0, pData, &dstBufInfo);
    ASSERT_EQ(0, rv);
  }

  ASSERT_EQ(1, dstBufInfo.iBufferStatus);

  // Verify that the decoded YUV content matches our original pattern (high PSNR)
  int decodedWidthU = dstBufInfo.UsrData.sSystemBuffer.iWidth >> 1;
  int decodedHeightU = dstBufInfo.UsrData.sSystemBuffer.iHeight >> 1;
  int strideDecY = dstBufInfo.UsrData.sSystemBuffer.iStride[0];
  int strideDecChroma = dstBufInfo.UsrData.sSystemBuffer.iStride[1];

  uint8_t* decY = pData[0];
  uint8_t* decU = pData[1];
  uint8_t* decV = pData[2];

  ASSERT_TRUE(decY != nullptr);
  ASSERT_TRUE(decU != nullptr);
  ASSERT_TRUE(decV != nullptr);

  double psnrY = CalculatePlanePsnr(bufY.data(), strideY, decY, strideDecY, param.iPicWidth, param.iPicHeight);
  double psnrU = CalculatePlanePsnr(bufU.data(), strideU, decU, strideDecChroma, decodedWidthU, decodedHeightU);
  double psnrV = CalculatePlanePsnr(bufV.data(), strideV, decV, strideDecChroma, decodedWidthU, decodedHeightU);

  // With lossless QP=0, PSNR should be extremely high (effectively identical)
  EXPECT_GT(psnrY, 40.0);
  EXPECT_GT(psnrU, 40.0);
  EXPECT_GT(psnrV, 40.0);

  WelsDestroyDecoder(decoder);
}

// This test verifies that the encoder safely returns early and avoids invalid
// memory access (no crash / ASan error) when the input source picture has U or
// V strides that are smaller than the required width/2.
TEST_F(EncoderInitTest, CustomChromaPlaneStridesInvalidSrc) {
  SEncParamExt param;
  encoder_->GetDefaultParams(&param);

  param.iUsageType = CAMERA_VIDEO_REAL_TIME;
  param.iPicWidth = 64;
  param.iPicHeight = 64;
  param.fMaxFrameRate = 30.0f;
  param.iSpatialLayerNum = 1;
  param.iRCMode = RC_OFF_MODE;

  param.sSpatialLayers[0].iVideoWidth = param.iPicWidth;
  param.sSpatialLayers[0].iVideoHeight = param.iPicHeight;
  param.sSpatialLayers[0].fFrameRate = param.fMaxFrameRate;
  param.sSpatialLayers[0].sSliceArgument.uiSliceMode = SM_SINGLE_SLICE;
  param.sSpatialLayers[0].iDLayerQp = 0;

  int rv = encoder_->InitializeExt(&param);
  ASSERT_EQ(0, rv);

  SFrameBSInfo info;
  memset(&info, 0, sizeof(SFrameBSInfo));

  // Configure invalid strides: U stride is 16, which is smaller than width/2 (32).
  int strideY = 64;
  int strideU = 16; // Invalid: must be >= 32
  int strideV = 32;

  // Generate pattern (alternative pattern is not strictly needed but we'll use a simple fill)
  std::vector<uint8_t> bufY(strideY * param.iPicHeight, 128);
  std::vector<uint8_t> bufU(strideU * (param.iPicHeight >> 1), 100);
  std::vector<uint8_t> bufV(strideV * (param.iPicHeight >> 1), 200);

  SSourcePicture pic;
  memset(&pic, 0, sizeof(SSourcePicture));
  pic.iPicWidth = param.iPicWidth;
  pic.iPicHeight = param.iPicHeight;
  pic.iColorFormat = videoFormatI420;
  pic.iStride[0] = strideY;
  pic.iStride[1] = strideU;
  pic.iStride[2] = strideV;
  pic.pData[0] = bufY.data();
  pic.pData[1] = bufU.data();
  pic.pData[2] = bufV.data();

  // This should reject the frame and return cmUnsupportedData
  rv = encoder_->EncodeFrame(&pic, &info);
  ASSERT_EQ(cmUnsupportedData, rv);
}

// A source picture is allowed to exceed the per-frame macroblock limit as long
// as the spatial layer it is coded into does not: the preprocessor downsamples
// the input before it is encoded. MAX_MBS_PER_FRAME bounds the coded frame, not
// the picture handed to EncodeFrame, and callers rely on that to encode a large
// capture into a smaller stream while leaving iPicWidth/iPicHeight at the
// capture size.
TEST_F(EncoderInitTest, SourceLargerThanMaxMbsPerFrame) {
  // MAX_MBS_PER_FRAME (36864) macroblocks of 16x16 luma samples. Spelled out
  // here because the limit lives in an internal header.
  const int kMaxPixelsPerFrame = 36864 * 256;
  const int kLayerWidth = 2048;
  const int kLayerHeight = 1280;

  SEncParamExt param;
  encoder_->GetDefaultParams(&param);

  param.iUsageType = CAMERA_VIDEO_REAL_TIME;
  param.iPicWidth = 4096;
  param.iPicHeight = 2560;
  param.fMaxFrameRate = 30.0f;
  param.iSpatialLayerNum = 1;
  param.iRCMode = RC_OFF_MODE;

  ASSERT_GT(param.iPicWidth * param.iPicHeight, kMaxPixelsPerFrame);
  ASSERT_LE(kLayerWidth * kLayerHeight, kMaxPixelsPerFrame);

  param.sSpatialLayers[0].iVideoWidth = kLayerWidth;
  param.sSpatialLayers[0].iVideoHeight = kLayerHeight;
  param.sSpatialLayers[0].fFrameRate = param.fMaxFrameRate;
  param.sSpatialLayers[0].sSliceArgument.uiSliceMode = SM_SINGLE_SLICE;
  param.sSpatialLayers[0].iDLayerQp = 26;

  int rv = encoder_->InitializeExt(&param);
  ASSERT_EQ(0, rv);

  const int strideY = param.iPicWidth;
  const int strideUV = param.iPicWidth >> 1;
  std::vector<uint8_t> bufY(strideY * param.iPicHeight);
  std::vector<uint8_t> bufU(strideUV * (param.iPicHeight >> 1));
  std::vector<uint8_t> bufV(strideUV * (param.iPicHeight >> 1));
  GeneratePattern(bufY.data(), strideY, bufU.data(), strideUV, bufV.data(),
                  strideUV, param.iPicWidth, param.iPicHeight);

  SSourcePicture pic;
  memset(&pic, 0, sizeof(SSourcePicture));
  pic.iPicWidth = param.iPicWidth;
  pic.iPicHeight = param.iPicHeight;
  pic.iColorFormat = videoFormatI420;
  pic.iStride[0] = strideY;
  pic.iStride[1] = strideUV;
  pic.iStride[2] = strideUV;
  pic.pData[0] = bufY.data();
  pic.pData[1] = bufU.data();
  pic.pData[2] = bufV.data();

  SFrameBSInfo info;
  memset(&info, 0, sizeof(SFrameBSInfo));
  rv = encoder_->EncodeFrame(&pic, &info);
  ASSERT_EQ(0, rv);
  ASSERT_EQ(videoFrameTypeIDR, info.eFrameType);

  int len = 0;
  for (int i = 0; i < info.iLayerNum; ++i) {
    const SLayerBSInfo& layerInfo = info.sLayerInfo[i];
    for (int j = 0; j < layerInfo.iNalCount; ++j) {
      len += layerInfo.pNalLengthInByte[j];
    }
  }
  ASSERT_GT(len, 0);

  // The coded frame must carry the layer geometry, not the source geometry.
  ISVCDecoder* decoder = nullptr;
  rv = WelsCreateDecoder(&decoder);
  ASSERT_EQ(0, rv);
  ASSERT_TRUE(decoder != nullptr);

  SDecodingParam decParam;
  memset(&decParam, 0, sizeof(SDecodingParam));
  decParam.uiTargetDqLayer = UCHAR_MAX;
  decParam.eEcActiveIdc = ERROR_CON_SLICE_COPY;
  decParam.sVideoProperty.eVideoBsType = VIDEO_BITSTREAM_DEFAULT;
  rv = decoder->Initialize(&decParam);
  ASSERT_EQ(0, rv);

  unsigned char* pData[3] = {nullptr};
  SBufferInfo dstBufInfo;
  memset(&dstBufInfo, 0, sizeof(SBufferInfo));
  rv = decoder->DecodeFrame2(info.sLayerInfo[0].pBsBuf, len, pData, &dstBufInfo);
  ASSERT_EQ(0, rv);
  if (dstBufInfo.iBufferStatus == 0) {
    rv = decoder->DecodeFrame2(nullptr, 0, pData, &dstBufInfo);
    ASSERT_EQ(0, rv);
  }
  ASSERT_EQ(1, dstBufInfo.iBufferStatus);
  EXPECT_EQ(kLayerWidth, dstBufInfo.UsrData.sSystemBuffer.iWidth);
  EXPECT_EQ(kLayerHeight, dstBufInfo.UsrData.sSystemBuffer.iHeight);

  WelsDestroyDecoder(decoder);
}

// SSourcePicture.bPsnrY/U/V asks for the PSNR of a single frame and the result
// is handed back in SLayerBSInfo.rPsnr. 176 is not a multiple of 32, so the
// luma plane covers both the vectorized part of WelsCalcPsnr and the columns
// along the right edge that it sums itself.
TEST_F(EncoderInitTest, PerFramePsnr) {
  SEncParamExt param;
  encoder_->GetDefaultParams(&param);

  param.iUsageType = CAMERA_VIDEO_REAL_TIME;
  param.iPicWidth = 176;
  param.iPicHeight = 144;
  param.fMaxFrameRate = 30.0f;
  param.iSpatialLayerNum = 1;
  param.iRCMode = RC_OFF_MODE;

  param.sSpatialLayers[0].iVideoWidth = param.iPicWidth;
  param.sSpatialLayers[0].iVideoHeight = param.iPicHeight;
  param.sSpatialLayers[0].fFrameRate = param.fMaxFrameRate;
  param.sSpatialLayers[0].sSliceArgument.uiSliceMode = SM_SINGLE_SLICE;
  param.sSpatialLayers[0].iDLayerQp = 0;

  int rv = encoder_->InitializeExt(&param);
  ASSERT_EQ(0, rv);

  const int strideY = param.iPicWidth;
  const int strideU = param.iPicWidth >> 1;
  const int strideV = param.iPicWidth >> 1;
  std::vector<uint8_t> bufY(strideY * param.iPicHeight);
  std::vector<uint8_t> bufU(strideU * (param.iPicHeight >> 1));
  std::vector<uint8_t> bufV(strideV * (param.iPicHeight >> 1));
  GeneratePattern(bufY.data(), strideY, bufU.data(), strideU, bufV.data(), strideV, param.iPicWidth, param.iPicHeight);

  SSourcePicture pic;
  memset(&pic, 0, sizeof(SSourcePicture));
  pic.iPicWidth = param.iPicWidth;
  pic.iPicHeight = param.iPicHeight;
  pic.iColorFormat = videoFormatI420;
  pic.iStride[0] = strideY;
  pic.iStride[1] = strideU;
  pic.iStride[2] = strideV;
  pic.pData[0] = bufY.data();
  pic.pData[1] = bufU.data();
  pic.pData[2] = bufV.data();

  SFrameBSInfo info;

  // nothing was asked for, so nothing is reported
  memset(&info, 0, sizeof(SFrameBSInfo));
  rv = encoder_->EncodeFrame(&pic, &info);
  ASSERT_EQ(0, rv);
  ASSERT_GT(info.iLayerNum, 0);
  EXPECT_FLOAT_EQ(0.0f, info.sLayerInfo[0].rPsnr[0]);
  EXPECT_FLOAT_EQ(0.0f, info.sLayerInfo[0].rPsnr[1]);
  EXPECT_FLOAT_EQ(0.0f, info.sLayerInfo[0].rPsnr[2]);

  // ask for a single component, the other two stay untouched
  memset(&info, 0, sizeof(SFrameBSInfo));
  pic.bPsnrY = true;
  rv = encoder_->EncodeFrame(&pic, &info);
  ASSERT_EQ(0, rv);
  ASSERT_GT(info.iLayerNum, 0);
  EXPECT_GT(info.sLayerInfo[0].rPsnr[0], 30.0f);
  EXPECT_LE(info.sLayerInfo[0].rPsnr[0], 99.99f);
  EXPECT_FLOAT_EQ(0.0f, info.sLayerInfo[0].rPsnr[1]);
  EXPECT_FLOAT_EQ(0.0f, info.sLayerInfo[0].rPsnr[2]);

  // ask for all three of them
  memset(&info, 0, sizeof(SFrameBSInfo));
  pic.bPsnrU = true;
  pic.bPsnrV = true;
  rv = encoder_->EncodeFrame(&pic, &info);
  ASSERT_EQ(0, rv);
  ASSERT_GT(info.iLayerNum, 0);
  for (int i = 0; i < 3; ++i) {
    EXPECT_GT(info.sLayerInfo[0].rPsnr[i], 30.0f) << "component " << i;
    EXPECT_LE(info.sLayerInfo[0].rPsnr[i], 99.99f) << "component " << i;
  }
}

// iMinQp/iMaxQp set by ENCODER_OPTION_SVC_ENCODE_PARAM_EXT while encoding take
// effect from the next frame without an IDR, and a range that is not set keeps
// the one in use.
TEST_F(EncoderInitTest, QpRangeChangedWhileEncoding) {
  const int kWidth = 320;
  const int kHeight = 192;
  SEncParamExt param;
  encoder_->GetDefaultParams(&param);
  param.iUsageType = CAMERA_VIDEO_REAL_TIME;
  param.iPicWidth = kWidth;
  param.iPicHeight = kHeight;
  param.fMaxFrameRate = 30.0f;
  param.iSpatialLayerNum = 1;
  param.iTemporalLayerNum = 2;
  param.iRCMode = RC_BITRATE_MODE;
  param.iTargetBitrate = 300000;
  param.bEnableFrameSkip = false;
  param.bEnableSceneChangeDetect = false; // it would insert an IDR of its own
  param.iMinQp = 20;
  param.iMaxQp = 30;
  param.sSpatialLayers[0].iVideoWidth = kWidth;
  param.sSpatialLayers[0].iVideoHeight = kHeight;
  param.sSpatialLayers[0].fFrameRate = param.fMaxFrameRate;
  param.sSpatialLayers[0].iSpatialBitrate = param.iTargetBitrate;
  ASSERT_EQ(0, encoder_->InitializeExt(&param));

  int frameSize = kWidth * kHeight * 3 / 2;
  BufferedData buf;
  buf.SetLength(frameSize);
  ASSERT_EQ(buf.Length(), (size_t)frameSize);

  SSourcePicture pic;
  memset(&pic, 0, sizeof(SSourcePicture));
  pic.iPicWidth = kWidth;
  pic.iPicHeight = kHeight;
  pic.iColorFormat = videoFormatI420;
  pic.iStride[0] = kWidth;
  pic.iStride[1] = pic.iStride[2] = kWidth >> 1;
  pic.pData[0] = buf.data();
  pic.pData[1] = pic.pData[0] + kWidth * kHeight;
  pic.pData[2] = pic.pData[1] + (kWidth * kHeight >> 2);
  GeneratePattern(pic.pData[0], pic.iStride[0], pic.pData[1], pic.iStride[1],
                  pic.pData[2], pic.iStride[2], kWidth, kHeight);

  // {iMinQp, iMaxQp} passed in, and the range expected to be in use after it;
  // the temporal layer above the base one may go 2 higher
  const int kRange[4][4] = {
    {20, 30, 20, 30}, // as initialized
    {40, 45, 40, 45},
    {0, 51, 40, 45},  // not set: kept
    {12, 14, 12, 14}
  };
  int frame = 0;
  for (int step = 0; step < 4; ++step) {
    if (step > 0) {
      param.iMinQp = kRange[step][0];
      param.iMaxQp = kRange[step][1];
      ASSERT_EQ(0, encoder_->SetOption(ENCODER_OPTION_SVC_ENCODE_PARAM_EXT, &param));
    }
    for (int i = 0; i < 6; ++i, ++frame) {
      for (int k = 0; k < kWidth * kHeight; k += 7) {
        pic.pData[0][k] = (unsigned char)(pic.pData[0][k] + 31 * (frame + 1));
      }
      pic.uiTimeStamp = frame * 33;
      SFrameBSInfo info;
      memset(&info, 0, sizeof(SFrameBSInfo));
      ASSERT_EQ(0, encoder_->EncodeFrame(&pic, &info)) << "frame " << frame;
      ASSERT_NE(videoFrameTypeSkip, info.eFrameType) << "frame " << frame;
      if (frame > 0) {
        EXPECT_EQ(videoFrameTypeP, info.eFrameType) << "frame " << frame;
      }
      SEncoderStatistics stat;
      memset(&stat, 0, sizeof(stat));
      ASSERT_EQ(0, encoder_->GetOption(ENCODER_OPTION_GET_STATISTICS, &stat));
      EXPECT_GE((int)stat.uiAverageFrameQP, kRange[step][2]) << "step " << step << " frame " << frame;
      EXPECT_LE((int)stat.uiAverageFrameQP, kRange[step][3] + 2) << "step " << step << " frame " << frame;
    }
  }
  ASSERT_EQ(0, encoder_->Uninitialize());
}

// iBitsVaryPercentage of SEncParamExt: not set gives the same stream as the
// default of 10, another value changes rate control, an invalid one is refused.
static bool EncodeWithBitsVary(int iBitsVaryPercentage, std::vector<unsigned char>& stream) {
  const int kWidth = 320;
  const int kHeight = 192;
  ISVCEncoder* encoder = NULL;
  if (WelsCreateSVCEncoder(&encoder) != 0 || encoder == NULL) {
    return false;
  }
  SEncParamExt param;
  encoder->GetDefaultParams(&param);
  param.iUsageType = CAMERA_VIDEO_REAL_TIME;
  param.iPicWidth = kWidth;
  param.iPicHeight = kHeight;
  param.fMaxFrameRate = 30.0f;
  param.iSpatialLayerNum = 1;
  param.iRCMode = RC_BITRATE_MODE;
  param.iTargetBitrate = 200000;
  param.bEnableFrameSkip = false;
  param.bEnableSceneChangeDetect = false;
  param.iBitsVaryPercentage = iBitsVaryPercentage;
  param.sSpatialLayers[0].iVideoWidth = kWidth;
  param.sSpatialLayers[0].iVideoHeight = kHeight;
  param.sSpatialLayers[0].fFrameRate = param.fMaxFrameRate;
  param.sSpatialLayers[0].iSpatialBitrate = param.iTargetBitrate;
  bool ok = (encoder->InitializeExt(&param) == 0);

  int frameSize = kWidth * kHeight * 3 / 2;
  BufferedData buf;
  buf.SetLength(frameSize);
  ok = ok && (buf.Length() == (size_t)frameSize);
  if (ok) {
    SSourcePicture pic;
    memset(&pic, 0, sizeof(SSourcePicture));
    pic.iPicWidth = kWidth;
    pic.iPicHeight = kHeight;
    pic.iColorFormat = videoFormatI420;
    pic.iStride[0] = kWidth;
    pic.iStride[1] = pic.iStride[2] = kWidth >> 1;
    pic.pData[0] = buf.data();
    pic.pData[1] = pic.pData[0] + kWidth * kHeight;
    pic.pData[2] = pic.pData[1] + (kWidth * kHeight >> 2);
    GeneratePattern(pic.pData[0], pic.iStride[0], pic.pData[1], pic.iStride[1],
                    pic.pData[2], pic.iStride[2], kWidth, kHeight);
    for (int frame = 0; ok && frame < 30; ++frame) {
      // the amount of change differs from frame to frame, so that rate control has something to react to
      const int kStep = (frame % 5 == 4) ? 3 : 11;
      for (int k = 0; k < kWidth * kHeight; k += kStep) {
        pic.pData[0][k] = (unsigned char)(pic.pData[0][k] + 31 * (frame + 1));
      }
      pic.uiTimeStamp = frame * 33;
      SFrameBSInfo info;
      memset(&info, 0, sizeof(SFrameBSInfo));
      ok = (encoder->EncodeFrame(&pic, &info) == 0);
      for (int i = 0; ok && i < info.iLayerNum; ++i) {
        const SLayerBSInfo& layer = info.sLayerInfo[i];
        int len = 0;
        for (int j = 0; j < layer.iNalCount; ++j) {
          len += layer.pNalLengthInByte[j];
        }
        stream.insert(stream.end(), layer.pBsBuf, layer.pBsBuf + len);
      }
    }
  }
  encoder->Uninitialize();
  WelsDestroySVCEncoder(encoder);
  return ok;
}

TEST_F(EncoderInitTest, BitsVaryPercentage) {
  std::vector<unsigned char> notSet, ten, hundred, invalid;
  ASSERT_TRUE(EncodeWithBitsVary(0, notSet));
  ASSERT_TRUE(EncodeWithBitsVary(10, ten));
  ASSERT_TRUE(EncodeWithBitsVary(100, hundred));
  ASSERT_FALSE(notSet.empty());
  EXPECT_TRUE(notSet == ten);
  EXPECT_FALSE(hundred == ten);
  EXPECT_FALSE(EncodeWithBitsVary(101, invalid));
  EXPECT_FALSE(EncodeWithBitsVary(-1, invalid));
}

// Two encoders in one process with different thread numbers. Each has a thread
// pool of its own, so both keep encoding with their own slice threads, and
// closing one of them must not disturb the other.
TEST_F(EncoderInitTest, MultipleEncodersDifferentThreadNum) {
  const int kWidth = 640;
  const int kHeight = 480;
  const int kThreadNum[2] = {2, 4};
  ISVCEncoder* encoders[2] = {encoder_, NULL};
  ASSERT_EQ(0, WelsCreateSVCEncoder(&encoders[1]));
  ASSERT_TRUE(encoders[1] != NULL);

  for (int i = 0; i < 2; ++i) {
    SEncParamExt param;
    encoders[i]->GetDefaultParams(&param);
    param.iUsageType = CAMERA_VIDEO_REAL_TIME;
    param.iPicWidth = kWidth;
    param.iPicHeight = kHeight;
    param.fMaxFrameRate = 30.0f;
    param.iSpatialLayerNum = 1;
    param.iMultipleThreadIdc = kThreadNum[i];
    param.iRCMode = RC_OFF_MODE;
    param.sSpatialLayers[0].iVideoWidth = kWidth;
    param.sSpatialLayers[0].iVideoHeight = kHeight;
    param.sSpatialLayers[0].fFrameRate = param.fMaxFrameRate;
    param.sSpatialLayers[0].sSliceArgument.uiSliceMode = SM_FIXEDSLCNUM_SLICE;
    param.sSpatialLayers[0].sSliceArgument.uiSliceNum = 4;
    param.sSpatialLayers[0].iDLayerQp = 28;
    ASSERT_EQ(0, encoders[i]->InitializeExt(&param));
  }

  int frameSize = kWidth * kHeight * 3 / 2;
  BufferedData buf;
  buf.SetLength(frameSize);
  ASSERT_EQ(buf.Length(), (size_t)frameSize);

  SSourcePicture pic;
  memset(&pic, 0, sizeof(SSourcePicture));
  pic.iPicWidth = kWidth;
  pic.iPicHeight = kHeight;
  pic.iColorFormat = videoFormatI420;
  pic.iStride[0] = kWidth;
  pic.iStride[1] = pic.iStride[2] = kWidth >> 1;
  pic.pData[0] = buf.data();
  pic.pData[1] = pic.pData[0] + kWidth * kHeight;
  pic.pData[2] = pic.pData[1] + (kWidth * kHeight >> 2);
  GeneratePattern(pic.pData[0], pic.iStride[0], pic.pData[1], pic.iStride[1],
                  pic.pData[2], pic.iStride[2], kWidth, kHeight);

  for (int frame = 0; frame < 6; ++frame) {
    // the second encoder is closed halfway
    if (frame == 3) {
      ASSERT_EQ(0, encoders[1]->Uninitialize());
      WelsDestroySVCEncoder(encoders[1]);
      encoders[1] = NULL;
    }
    pic.uiTimeStamp = frame * 33;
    pic.pData[0][frame] ^= 0x55;
    for (int i = 0; i < 2; ++i) {
      if (encoders[i] == NULL) {
        continue;
      }
      SFrameBSInfo info;
      memset(&info, 0, sizeof(SFrameBSInfo));
      ASSERT_EQ(0, encoders[i]->EncodeFrame(&pic, &info)) << "encoder " << i << " frame " << frame;
      ASSERT_GT(info.iLayerNum, 0);
      EXPECT_EQ(4, info.sLayerInfo[info.iLayerNum - 1].iNalCount) << "encoder " << i << " frame " << frame;
    }
  }
}
