#include "Timer.h"

#include "opencv2/opencv.hpp"
#include "opencv2/features2d.hpp"
#include <iostream>
#include <random>
#include <string>
#include <fstream>

void printUsage() {
	std::cout << "USAGE:" << std::endl;
	std::cout << "objectReplacement <video file> <target image> <replacement image>" << std::endl;
	std::cout << "                  [match ratio] [RANSAC threhsold] [min inliers]" << std::endl << std::endl;
	std::cout << "  <video file> video in which to replace target with replacement" << std::endl;
	std::cout << "  <target image> an image to look for in the video" << std::endl;
	std::cout << "  <repalcement image> the image to overwrite the target with" << std::endl;
	std::cout << "  [match ratio] (optional, default 0.8) threshold to reject ambiguous matches" << std::endl;
	std::cout << "  [RANSAC threshold] (optional, default 3.0) threshold (in pixels) to accept a feature match in RANSAC" << std::endl;
	std::cout << "  [min inliers] (optional, default 4) minimum number of inlier features to keep matches" << std::endl << std::endl;
	std::cout << "Optional parameters are read in order, so if you just want to change [min inliers] you will need" << std::endl;
	std::cout << "to provide default values for [match ratio] and [RANSAC threshold] so if want a minimum of 20 inliers:" << std::endl;
	std::cout << "  objectReplacement input.mp4 target.png replacement.png 0.8 3.0 20" << std::endl;
}

int main(int argc, char* argv[]) {

	// random number generator setup for exporting videos for accuracy testing
	std::random_device rd;

	std::mt19937 gen(rd());

	std::uniform_int_distribution<int> distrib(1, 10000);

	// Check command line parameters
	if (argc < 4 || argc > 7) {
		std::cout << argc << std::endl;
		printUsage();

		for (int i = 0; i < argc; ++i) {
			std::cout << i << ": " << argv[i] << std::endl;
		}
		exit(-1);
	}

	// The video input file
	cv::VideoCapture video(argv[1]);
	if (!video.isOpened()) {
		std::cerr << "Could not open video file " << argv[1] << std::endl;
		exit(-2);
	}

	// Target image to look for in each frame
	cv::Mat target = cv::imread(argv[2], cv::IMREAD_COLOR);
	if (target.empty()) {
		std::cerr << "Could not read target image from " << argv[2] << std::endl;
		exit(-3);
	}

	// Replacement image to write over each frame where the target is found
	cv::Mat replacement = cv::imread(argv[3], cv::IMREAD_COLOR);
	if (replacement.empty()) {
		std::cerr << "Could not read target image from " << argv[2] << std::endl;
		exit(-4);
	}

	// The two images should be the same size, if not it might get weird...
	if (target.size() != replacement.size()) {
		std::cerr << "Target and replacement images are different sizes, this might get weird" << std::endl;
		std::cerr << "Target size: " << target.size() << " != Replacement size: " << replacement.size() << std::endl;
	}

	// Paramters to experiment with initialised to default unless provided
	
	// Ratio threshold used to disambiguate feature matches
	double ratioThreshold = 0.8;
	if (argc >= 5) {
		ratioThreshold = std::stod(argv[4]);
		if (ratioThreshold <= 0 || ratioThreshold > 1) {
			std::cerr << "Invalid ratio threshold '" << argv[5] << "'" << std::endl;
			std::cerr << "Ratio threshold should be in the range (0,1]" << std::endl;
		}

	}

	// Threshold in pixels for matches to be considered an inlier in homography estimation
	double ransacThreshold = 3.0;
	if (argc >= 6) {
		ransacThreshold = std::stod(argv[5]);
		if (ransacThreshold <= 0) {
			std::cerr << "Invalid RANSAC threshold '" << argv[5] << "'" << std::endl;
			std::cerr << "RANSAC threshold should be strictly positive" << std::endl;
		}
	}

	// Minimum number of inlier matches to accept that the target has been found
	// Note that at least four are required to estimate a homography
	int minInliers = 4;
	if (argc == 7) {
		minInliers = std::stoi(argv[6]);
		if (minInliers < 4) {
			std::cerr << "Invalid inlier threshold '" << argv[6] << "'" << std::endl;
			std::cerr << "Minimum number of inliers should be at least 4" << std::endl;
		}
	}

	// retrieving fps, frame width, and frame height of video for exporting
	int fps = static_cast<int>(video.get(cv::CAP_PROP_FPS));
	int frameWidth = static_cast<int>(video.get(cv::CAP_PROP_FRAME_WIDTH));
	int frameHeight = static_cast<int>(video.get(cv::CAP_PROP_FRAME_HEIGHT));

	// filename generation for exporting
	std::string filename = "output_" + std::to_string(distrib(gen)) +
		"-" + std::to_string(ratioThreshold) +
		"=" + std::to_string(ransacThreshold) +
		"-" + std::to_string(minInliers) +
		".mp4";

	// initialisation of VideoWriter object to export replacement file for accuracy testing
	cv::VideoWriter writer(
		filename,
		cv::VideoWriter::fourcc('m', 'p', '4', 'v'),
		fps,
		cv::Size(frameWidth, frameHeight)
	);

	// open CSV file to write experimental results

	std::ofstream csvFile("C:\\Users\\ethru\\results1.csv", std::ios::app);
	if (!csvFile.is_open()) {
		std::cerr << "Error: Could not open CSV file for writing!" << std::endl;
		return -1;
	}	

	if (!writer.isOpened()) {
		std::cerr << "Error: Could not open video writer!" << std::endl;
		return -1;
	}

	std::cout << "Parameters: " << std::endl;
	std::cout << "Ratio Threshold:  " << ratioThreshold << std::endl;
	std::cout << "RANSAC Threshold: " << ransacThreshold << std::endl;
	std::cout << "Minimum inliers:  " << minInliers << std::endl;

	cv::namedWindow("Display");
	int noKey = cv::waitKey(10);

	/*************************************************
	 * Initialisation steps go here                  *
	 * - Create a SIFT detector and FLANN matcher    *
	 * - Detect features in the target image         *
	 * - Train the matcher using the target features *
	 *************************************************/

	// SIFT Detector Creation, and image feature detection
	cv::Ptr<cv::FeatureDetector> detector = cv::SIFT::create();
	std::vector<cv::KeyPoint> keypoints;
	cv::Mat descriptors;
	cv::Mat descriptors32f;
	detector->detectAndCompute(target, cv::noArray(), keypoints, descriptors);
	descriptors.convertTo(descriptors32f, CV_32F); // converting into the format necessary for the matcher

	// Matcher initialisation and training
	cv::Ptr<cv::DescriptorMatcher> matcher = cv::FlannBasedMatcher::create();
	std::vector<cv::Mat> train_desc;
	train_desc.push_back(descriptors32f);

	matcher->add(train_desc);
	matcher->train();

	Timer frameTimer;
	cv::Mat frame;
	size_t frameCount = 0;

	// Loop until a key is pressed (or break on end of video)

	double totalTime = 0;
	Timer totalTimer;
	totalTimer.reset();

	while (cv::waitKey(10) == noKey) {

		// Read next frame - outside of timing loop
		video >> frame;
		if (frame.empty()) {
			// End of video, stop the loop
			break;
		}
		++frameCount;

		// Main timing loop - may want internal timers but avoid non-computational stuff in here
		// In particular I/O can disrupt timing as it can lead to processes blocking
		frameTimer.reset();

		/*****************************************
		 * Per-frame processing steps go here    *
		 * - Detect feautres in this frame       *
		 * - Match them to the target image      *
		 * - Filter matches with ratio test      *
		 * - Find Homography with RANSAC         *
		 * - If there are sufficient inliers:    *
		 *   + Warp replacement image over frame *
		 *****************************************/

		// Detecting features in the frame
		std::vector<cv::KeyPoint> frameKeyPoints;
		cv::Mat frameDescriptors;
		detector->detectAndCompute(frame, cv::noArray(), frameKeyPoints, frameDescriptors);

		//converting to format appropriate for matcher
		cv::Mat frameDescriptors32f;
		frameDescriptors.convertTo(frameDescriptors32f, CV_32F);

		// Matching frame features to target image features
		std::vector<std::vector<cv::DMatch>> matches;
		matcher->knnMatch(descriptors32f, frameDescriptors32f, matches, 2);

		// filtering out ambiguous matches with use of the ratio test with a given ratio threshold
		std::vector<cv::DMatch> goodMatches;
		std::vector<cv::Point2f> goodPts1, goodPts2;

		for (const auto& match : matches) {
			if (match.size() >= 2 &&
				match[0].distance < ratioThreshold * match[1].distance)
			{
				goodMatches.push_back(match[0]);
				goodPts1.push_back(keypoints[match[0].queryIdx].pt);
				goodPts2.push_back(frameKeyPoints[match[0].trainIdx].pt);
			}
		}

		// Homography computation with use of filtered matches
		cv::Mat outputFrame;
		std::vector<unsigned char> inliers;
		cv::Mat H;
		if (goodPts1.size() >= 4 && goodPts2.size() >= 4) {
			H = cv::findHomography(goodPts1, goodPts2, inliers, cv::RANSAC, ransacThreshold);	
		}
		else {
			H.release(); // skip homography if there aren't enough matches
		}

		int inlierCount = cv::countNonZero(inliers);
		//std::cout << inlierCount << std::endl;

		if (!H.empty() && inlierCount >= minInliers) {

			cv::Mat mosaic = frame.clone();
			cv::warpPerspective(replacement, mosaic, H, mosaic.size(), cv::INTER_NEAREST, cv::BORDER_TRANSPARENT);

			// Read the timer
			double frameTime = frameTimer.elapsed();
			totalTime += frameTime;
			// Reporting and image display outside of timing loop

			//std::cout << "Processing frame " << frameCount << " took " << frameTime << "s" << std::endl;
			outputFrame = mosaic;

			// preventing display of a blank image
			if (!H.empty()) {

				cv::imshow("Display", mosaic);
			}
			else {

				outputFrame = frame;
				cv::imshow("Display", frame);
			}
			

		} else {

			// displaying no warped image if there are insufficient outliers
			outputFrame = frame;
			cv::imshow("Display", frame);

		}
		
		// writing the frame for the video to be exported
		writer.write(outputFrame);
		
	}

	writer.release();

	totalTime = totalTimer.elapsed();
	csvFile << argv[1] << "," << ratioThreshold << "," << ransacThreshold << "," << minInliers << "," << totalTime << "," << filename << "\n";
	std::cout << "Total Time Taken: " << totalTime << std::endl;

	return 0;
}