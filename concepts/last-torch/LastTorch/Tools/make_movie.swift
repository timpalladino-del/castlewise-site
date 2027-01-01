// Turns numbered pictures and a sound into a film, with what every Mac has:
//   swift make_movie.swift <out.mp4> <width> <height> <megabits> <sound.wav or -> <folder of pictures> [<folder> ...]
import AVFoundation
import CoreGraphics
import Foundation
import ImageIO

let a = CommandLine.arguments
let out = URL(fileURLWithPath: a[1]), W = Int(a[2])!, H = Int(a[3])!, rate = Double(a[4])! * 1_000_000, fps: Int32 = 30
let files = a[6...].flatMap { dir in ((try? FileManager.default.contentsOfDirectory(atPath: dir)) ?? []).filter { $0.hasSuffix(".png") }.sorted().map { URL(fileURLWithPath: dir + "/" + $0) } }
try? FileManager.default.removeItem(at: out)
let writer = try! AVAssetWriter(outputURL: out, fileType: .mp4); writer.shouldOptimizeForNetworkUse = true
let video = AVAssetWriterInput(mediaType: .video, outputSettings: [AVVideoCodecKey: AVVideoCodecType.h264, AVVideoWidthKey: W, AVVideoHeightKey: H,
	AVVideoCompressionPropertiesKey: [AVVideoAverageBitRateKey: rate, AVVideoProfileLevelKey: AVVideoProfileLevelH264HighAutoLevel, AVVideoMaxKeyFrameIntervalKey: 90, AVVideoExpectedSourceFrameRateKey: 30]])
let feed = AVAssetWriterInputPixelBufferAdaptor(assetWriterInput: video, sourcePixelBufferAttributes: [kCVPixelBufferPixelFormatTypeKey as String: kCVPixelFormatType_32BGRA, kCVPixelBufferWidthKey as String: W, kCVPixelBufferHeightKey as String: H])
writer.add(video)
var sound: AVAssetWriterInput?, reader: AVAssetReader?, track: AVAssetReaderTrackOutput?
if a[5] != "-" {
	let asset = AVURLAsset(url: URL(fileURLWithPath: a[5])); reader = try! AVAssetReader(asset: asset)
	let ready = DispatchSemaphore(value: 0); var found: AVAssetTrack?; Task { found = try? await asset.loadTracks(withMediaType: .audio).first; ready.signal() }; ready.wait()
	track = AVAssetReaderTrackOutput(track: found!, outputSettings: [AVFormatIDKey: kAudioFormatLinearPCM, AVLinearPCMBitDepthKey: 16, AVLinearPCMIsFloatKey: false, AVLinearPCMIsBigEndianKey: false, AVLinearPCMIsNonInterleaved: false])
	reader!.add(track!); sound = AVAssetWriterInput(mediaType: .audio, outputSettings: [AVFormatIDKey: kAudioFormatMPEG4AAC, AVSampleRateKey: 44100, AVNumberOfChannelsKey: 1, AVEncoderBitRateKey: 128000]); writer.add(sound!); reader!.startReading()
}
writer.startWriting(); writer.startSession(atSourceTime: .zero)
let done = DispatchGroup()
if let sound, let track { done.enter(); sound.requestMediaDataWhenReady(on: DispatchQueue(label: "sound")) { while sound.isReadyForMoreMediaData { if let s = track.copyNextSampleBuffer() { sound.append(s) } else { sound.markAsFinished(); done.leave(); break } } } }
let space = CGColorSpace(name: CGColorSpace.sRGB)!, many = 8
for start in stride(from: 0, to: files.count, by: many) {
	let n = min(many, files.count - start); var frames = [CVPixelBuffer?](repeating: nil, count: n); let lock = NSLock()
	DispatchQueue.concurrentPerform(iterations: n) { i in
		autoreleasepool {
			var b: CVPixelBuffer?; CVPixelBufferCreate(nil, W, H, kCVPixelFormatType_32BGRA, [kCVPixelBufferIOSurfacePropertiesKey: [:]] as CFDictionary, &b); CVPixelBufferLockBaseAddress(b!, [])
			let c = CGContext(data: CVPixelBufferGetBaseAddress(b!), width: W, height: H, bitsPerComponent: 8, bytesPerRow: CVPixelBufferGetBytesPerRow(b!), space: space, bitmapInfo: CGImageAlphaInfo.noneSkipFirst.rawValue | CGBitmapInfo.byteOrder32Little.rawValue)!
			c.interpolationQuality = .high
			if let s = CGImageSourceCreateWithURL(files[start + i] as CFURL, nil), let p = CGImageSourceCreateImageAtIndex(s, 0, nil) { c.draw(p, in: CGRect(x: 0, y: 0, width: W, height: H)) }
			CVPixelBufferUnlockBaseAddress(b!, []); lock.lock(); frames[i] = b; lock.unlock()
		}
	}
	for i in 0..<n { while !video.isReadyForMoreMediaData { usleep(1000) }; feed.append(frames[i]!, withPresentationTime: CMTime(value: Int64(start + i), timescale: fps)) }
}
video.markAsFinished(); done.wait(); let end = DispatchSemaphore(value: 0); writer.finishWriting { end.signal() }; end.wait()
print("\(files.count) pictures, \(Double(files.count) / 30) s, \(writer.status == .completed ? "done" : "failed: \(String(describing: writer.error))")")
