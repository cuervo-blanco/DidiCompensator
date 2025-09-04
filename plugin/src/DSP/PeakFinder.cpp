#include <vector>
#include <algorithm>
#include <cmath>

#include "DidiCompensate/dsp/PeakFinder.h"
#include "DidiCompensate/core/Utils.h"

namespace audio_plugin::dsp {
void PeakFinder::findPeaks(std::vector<float> x0,
                           std::vector<int>& peakInds,
                           bool includeEndpoints,
                           float extrema) const
{
    auto minIt = std::ranges::min_element(x0);
    auto maxIt = std::ranges::max_element(x0);

    auto minIdx = std::ranges::distance(x0.begin(), minIt);
    auto maxIdx = std::ranges::distance(x0.begin(), maxIt);

    auto sel = (x0[(size_t) maxIdx] - x0[(size_t) minIdx]) / 4.0;
    auto len0 = x0.size();

    core::scalarProduct(extrema, x0, x0);

    std::vector<float> dx;
    core::diff(x0, dx);
    replace(dx.begin(), dx.end(), 0.0f, -PeakFinder::EPS);
    std::vector<float> dx0(dx.begin(), dx.end() - 1);
    std::vector<float> dx0_1(dx.begin() + 1, dx.end());
    std::vector<float> dx0_2;

    core::vectorElementsProduct(dx0, dx0_1, dx0_2);

    std::vector<int> ind;
    core::findIndicesLessThan(dx0_2, 0, ind);
    std::vector<float> x;
    float leftMin;
    int minMagIdx;
    float minMag;

    if(includeEndpoints) {
        core::selectElementsFromIndices(x0, ind, x);
        x.insert(x.begin(), x0[0]);
        x.insert(x.end(), x0[x0.size() - 1]);
        ind.insert(ind.begin(), 1);
        ind.insert(ind.end(), (int) len0);
        minMagIdx = distance(x.begin(), std::min_element(x.begin(), x.end()));
        minMag = x[minMagIdx];
        leftMin = minMag;
    } else {
        core::selectElementsFromIndices(x0, ind, x);
        if(x.size() > 2) {
            minMagIdx = distance(x.begin(), std::min_element(x.begin(), x.end()));
            minMag = x[minMagIdx];
            leftMin = x[0] < x0[0] ? x[0] : x0[0];
        }
    }

    int len = x.size();

    if(len > 2) {
        float tempMag = minMag;
        bool foundPeak = false;
        int ii;

        if(includeEndpoints) {
            std::vector<float> xSub0(x.begin(), x.begin() + 3);
            std::vector<float> xDiff;
            core::diff(xSub0, xDiff);

            std::vector<int> signDx;
            core::signVector(xDiff, signDx);

            if(signDx[0] <= 0) {
                if(signDx[0] == signDx[1]) {
                    x.erase(x.begin() + 1);
                    ind.erase(ind.begin() + 1);
                    len = len - 1;
                }
            } else {
                if(signDx[0] == signDx[1]) {
                    x.erase(x.begin());
                    ind.erase(ind.begin());
                    len = len - 1;
                }
            }
        }

        if(x[0] >= x[1]) {
            ii = 0;
        } else {
            ii = 1;
        }

        float maxPeaks = ceil((float) len / 2.0);
        std::vector<int> peakLoc(maxPeaks, 0);
        std::vector<float> peakMag(maxPeaks, 0.0);
        int cInd = 1;
        int tempLoc;

        while(ii < len) {
            ii = ii + 1; //This is a peak
            if(foundPeak) {
                tempMag = minMag;
                foundPeak = false;
            }

            if(x[ii - 1] > tempMag && x[ii - 1] > leftMin + sel) {
                tempLoc = ii - 1;
                tempMag = x[ii - 1];
            }

            if(ii == len) {
                break;
            }

            ii = ii + 1; // Move onto the valley

            if(! foundPeak && tempMag > sel + x[ii - 1]) {
                foundPeak = true; //We have found a peak
                leftMin = x[ii - 1];
                peakLoc[cInd - 1] = tempLoc; // Add peak to index
                peakMag[cInd - 1] = tempMag;
                cInd = cInd + 1;
            } else if(x[ii - 1] < leftMin) // New left minima
                leftMin = x[ii - 1];
        }

        if(includeEndpoints) {
            if(x[x.size() - 1] > tempMag && x[x.size() - 1] > leftMin + sel) {
                peakLoc[cInd - 1] = len - 1;
                peakMag[cInd - 1] = x[x.size() - 1];
                cInd = cInd + 1;
            } else if(! foundPeak && tempMag > minMag) {
                peakLoc[cInd - 1] = tempLoc;
                peakMag[cInd - 1] = tempMag;
                cInd = cInd + 1;
            }
        } else if(! foundPeak) {
            float minAux = x0[x0.size() - 1] < x[x.size() - 1] ? x0[x0.size() - 1] : x[x.size() - 1];
            if(x[x.size() - 1] > tempMag && x[x.size() - 1] > leftMin + sel) {
                peakLoc[cInd - 1] = len - 1;
                peakMag[cInd - 1] = x[x.size() - 1];
                cInd = cInd + 1;
            } else if(! tempMag > minAux + sel) {
                peakLoc[cInd - 1] = tempLoc;
                peakMag[cInd - 1] = tempMag;
                cInd = cInd + 1;
            }
        }

        if(cInd > 0) {
            std::vector<int> peakLocTmp(peakLoc.begin(), peakLoc.begin() + cInd - 1);
            core::selectElementsFromIndices(ind, peakLocTmp, peakInds);
        }
    }
}
} // namespace audio_plugin::dsp
