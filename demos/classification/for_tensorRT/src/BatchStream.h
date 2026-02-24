/*
 * Copyright (c) 2021, NVIDIA CORPORATION. All rights reserved.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
#ifndef BATCH_STREAM_H
#define BATCH_STREAM_H

#include "NvInfer.h"
#include "common.h"
#include <algorithm>
#include <stdio.h>
#include <vector>

class IBatchStream
{
public:
    virtual void reset(int firstBatch) = 0;
    virtual bool next() = 0;
    virtual void skip(int skipCount) = 0;
    virtual float* getBatch() = 0;
    virtual float* getLabels() = 0;
    virtual int getBatchesRead() const = 0;
    virtual int getBatchSize() const = 0;
    virtual nvinfer1::Dims getDims() const = 0;
};

class BatchStream : public IBatchStream
{
public:
    BatchStream(
        int batchSize, int maxBatches, std::string prefix, std::string suffix, std::vector<std::string> directories)
        : mBatchSize(batchSize)
        , mMaxBatches(maxBatches)
        , mPrefix(prefix)
        , mSuffix(suffix)
        , mDataDir(directories)
    {
        char _name_buf[50];
        std::snprintf(_name_buf, sizeof(_name_buf), "ILSVRC2012_val_%08d", 1);
        auto cpuImg = cv::imread(samplesCommon::locateFile(mPrefix + std::string(_name_buf) + mSuffix, mDataDir).c_str());
        cv::cuda::GpuMat img;
        img.upload(cpuImg);

        cv::cuda::GpuMat resized;
        nvinfer1::Dims3 m_inputDims(1,224,224);
        cv::cuda::resize(img, resized, cv::Size(m_inputDims.d[1], m_inputDims.d[2])); // TRT dims are (height, width) whereas OpenCV is (width, height)

        mDims.nbDims = 4;  // The number of dimensions.
        mDims.d[0] = 1; // Batch Size
        mDims.d[1] = 3; // Channels
        mDims.d[2] = 224; // Height
        mDims.d[3] = 224; // Width
        // ASSERT(mDims.d[0] > 0 && mDims.d[1] > 0 && mDims.d[2] > 0 && mDims.d[3] > 0);

        mImageSize = mDims.d[1] * mDims.d[2] * mDims.d[3];
        mBatch.resize(mBatchSize * mImageSize, 0);
        mLabels.resize(mBatchSize, 0);
        mFileBatch.resize(mDims.d[0] * mImageSize, 0);
        mFileLabels.resize(mDims.d[0], 0);
        reset(0);
    }

    BatchStream(int batchSize, int maxBatches, std::string prefix, std::vector<std::string> directories)
        : BatchStream(batchSize, maxBatches, prefix, ".batch", directories)
    {
    }

    BatchStream(
        int batchSize, int maxBatches, nvinfer1::Dims dims, std::string listFile, std::vector<std::string> directories)
        : mBatchSize(batchSize)
        , mMaxBatches(maxBatches)
        , mDims(dims)
        , mListFile(listFile)
        , mDataDir(directories)
    {
        mImageSize = mDims.d[1] * mDims.d[2] * mDims.d[3];
        mBatch.resize(mBatchSize * mImageSize, 0);
        mLabels.resize(mBatchSize, 0);
        mFileBatch.resize(mDims.d[0] * mImageSize, 0);
        mFileLabels.resize(mDims.d[0], 0);
        reset(0);
    }

    // Resets data members
    void reset(int firstBatch) override
    {
        mBatchCount = 0;
        mFileCount = 0;
        mFileBatchPos = mDims.d[0];
        skip(firstBatch);
    }

    // Advance to next batch and return true, or return false if there is no batch left.
    bool next() override
    {
        if (mBatchCount == mMaxBatches)
        {
            return false;
        }

        for (int csize = 1, batchPos = 0; batchPos < mBatchSize; batchPos += csize, mFileBatchPos += csize)
        {
            ASSERT(mFileBatchPos > 0 && mFileBatchPos <= mDims.d[0]);
            if (mFileBatchPos == mDims.d[0] && !update())
            {
                return false;
            }

            // copy the smaller of: elements left to fulfill the request, or elements left in the file buffer.
            csize = std::min(mBatchSize - batchPos, mDims.d[0] - mFileBatchPos);
            /* get FileBatch = mFileBatch.data(); */
            /* get Batch = mBatch.data() */
            std::copy_n(
                getFileBatch() + mFileBatchPos * mImageSize,
                csize * mImageSize,
                getBatch() + batchPos * mImageSize
            );
            std::copy_n(
                getFileLabels() + mFileBatchPos,
                csize,
                getLabels() + batchPos
            );
        }
        mBatchCount++;
        return true;
    }

    // Skips the batches
    void skip(int skipCount) override
    {
        if (mBatchSize >= mDims.d[0] && mBatchSize % mDims.d[0] == 0 && mFileBatchPos == mDims.d[0])
        {
            mFileCount += skipCount * mBatchSize / mDims.d[0];
            return;
        }

        int x = mBatchCount;
        for (int i = 0; i < skipCount; i++)
        {
            next();
        }
        mBatchCount = x;
    }

    float* getBatch() override
    {
        return mBatch.data();
    }

    float* getLabels() override
    {
        return mLabels.data();
    }

    int getBatchesRead() const override
    {
        return mBatchCount;
    }

    int getBatchSize() const override
    {
        return mBatchSize;
    }

    nvinfer1::Dims getDims() const override
    {
        return mDims;
    }

private:
    float* getFileBatch()
    {
        return mFileBatch.data();
    }

    float* getFileLabels()
    {
        return mFileLabels.data();
    }

    bool update()
    {
        if (mListFile.empty())
        {
            char _name_buf[30];
            std::snprintf(_name_buf, sizeof(_name_buf), "ILSVRC2012_val_%08d", ++mFileCount);
            std::string inputFileName = samplesCommon::locateFile(mPrefix + std::string(_name_buf) + mSuffix, mDataDir);
            auto cpuImg = cv::imread(inputFileName);
            std::cout << inputFileName << std::endl;
            cv::cvtColor(cpuImg, cpuImg, cv::COLOR_BGR2RGB);
            cv::resize(cpuImg, cpuImg, cv::Size(mDims.d[2], mDims.d[3]));
            std::vector<float> mean;
            std::vector<float> std;
            mean.push_back(0.485);
            mean.push_back(0.456);
            mean.push_back(0.406);
            std.push_back(0.229);
            std.push_back(0.224);
            std.push_back(0.225);
            long int volChl = mDims.d[2] * mDims.d[3];
            std::vector<float> data(samplesCommon::volume(mDims));

            for(int i = 0; i < cpuImg.rows; i++)
            {
                for(int j = 0; j < cpuImg.cols; j++)
                {
                    for(int k = 0; k < 3; k++){
                        cv::Vec3b &bgrPixel = cpuImg.at<cv::Vec3b>(i, j);
                        data[j + k*volChl + i *cpuImg.cols] =  ((float(bgrPixel[k]) / 255.0) - mean[k])/std[k] ;
                        // std::cout << data[0] << std::endl;
                    }
                }
            }
            /* Check Calibration Dataset Value*/
            /* x
            int cnt = 0;
            for (float item: data){
                if (cnt > 10){break;}
                std::cout << item << " ";
                cnt ++;
            } */
            std::copy_n(data.data(), mDims.d[0] * mImageSize, getFileBatch());

            // size_t readSize = fread(d, sizeof(int), 4, file);
            // size_t readInputCount = fread(getFileBatch(), sizeof(float), mDims.d[0] * mImageSize, file);
            // size_t readLabelCount = fread(getFileLabels(), sizeof(float), mDims.d[0], file);
        }
        mFileBatchPos = 0;
        return true;
    }

    int mBatchSize{0};
    int mMaxBatches{0};
    int mBatchCount{0};
    int mFileCount{0};
    int mFileBatchPos{0};
    int mImageSize{0};
    std::vector<float> mBatch;         //!< Data for the batch
    std::vector<float> mLabels;        //!< Labels for the batch
    std::vector<float> mFileBatch;     //!< List of image files
    std::vector<float> mFileLabels;    //!< List of label files
    std::string mPrefix;               //!< Batch file name prefix
    std::string mSuffix;               //!< Batch file name suffix
    nvinfer1::Dims mDims;              //!< Input dimensions
    std::string mListFile;             //!< File name of the list of image names
    std::vector<std::string> mDataDir; //!< Directories where the files can be found
};

#endif
