import Foundation
import Metal
import Darwin

struct Params {
    var width: UInt32
    var height: UInt32
    var depth: UInt32
    var level: UInt32
    var boundsX: UInt32
    var boundsY: UInt32
    var boundsW: UInt32
    var boundsH: UInt32
}

struct RectUniforms {
    var x: Float
    var y: Float
    var w: Float
    var h: Float
    var color: SIMD4<Float>
}

struct Row: Codable {
    let method: String
    let format: String
    let storage: String
    let width: Int
    let height: Int
    let depth: Int
    let trial: Int
    let gpuMs: Double
    let wallMs: Double
    let logicalScratchBytes: Int
    let allocatedScratchBytes: Int
    let physFootprintBeforeBytes: UInt64
    let physFootprintAfterBytes: UInt64
    let maxCpuError: Float
}

enum BenchError: Error { case msg(String) }
func req<T>(_ v: T?, _ m: String) throws -> T {
    guard let v = v else { throw BenchError.msg(m) }
    return v
}

func currentPhysFootprint() -> UInt64 {
    var info = task_vm_info_data_t()
    var count = mach_msg_type_number_t(MemoryLayout<task_vm_info_data_t>.size / MemoryLayout<natural_t>.size)
    let kr = withUnsafeMutablePointer(to: &info) {
        $0.withMemoryRebound(to: integer_t.self, capacity: Int(count)) {
            task_info(mach_task_self_, task_flavor_t(TASK_VM_INFO), $0, &count)
        }
    }
    return kr == KERN_SUCCESS ? info.phys_footprint : 0
}

func parseFormat(_ s: String) throws -> (MTLPixelFormat, Int, Float) {
    switch s {
    case "rgba8Unorm": return (.rgba8Unorm, 4, 0.025)
    case "rgba16Float": return (.rgba16Float, 8, 0.005)
    case "rgba32Float": return (.rgba32Float, 16, 0.00005)
    default: throw BenchError.msg("unknown format: \(s)")
    }
}

func rectSpec(w: Int, h: Int, l: Int, top: Bool) -> (Int, Int, Int, Int, SIMD4<Float>) {
    let k = l * 17 + (top ? 31 : 0)
    let left = (k % 13) * w / 40
    let upper = ((k * 3) % 11) * h / 40
    let right = min(w, left + w * (top ? 5 : 7) / 8)
    let lower = min(h, upper + h * (top ? 6 : 7) / 8)
    let a: Float = top ? 0.75 : 0.625
    let r = Float((k + 1) % 7) / 6.0 * a
    let g = Float((k + 3) % 11) / 10.0 * a
    let b = Float((k + 5) % 13) / 12.0 * a
    return (left, upper, right, lower, SIMD4<Float>(r, g, b, a))
}

func cpuEval(x: Int, y: Int, w: Int, h: Int, depth: Int) -> SIMD4<Float> {
    func over(_ s: SIMD4<Float>, _ d: SIMD4<Float>) -> SIMD4<Float> { s + d * (1 - s.w) }
    var c = SIMD4<Float>.zero
    for l in stride(from: depth - 1, through: 0, by: -1) {
        let (bl, bu, br, bd, bc) = rectSpec(w: w, h: h, l: l, top: false)
        let (tl, tu, tr, td, tc) = rectSpec(w: w, h: h, l: l, top: true)
        let bot = (x >= bl && x < br && y >= bu && y < bd) ? bc : .zero
        let top = (x >= tl && x < tr && y >= tu && y < td) ? tc : .zero
        let op = 0.55 + 0.1 * Float(l % 4)
        c = over(top, over(c, bot)) * op
        if l == 0 { c = over(c, SIMD4<Float>(repeating: 1.0)) }
    }
    return c
}

func run() throws {
    let args = CommandLine.arguments
    guard args.count >= 8 else {
        throw BenchError.msg("usage: baseline_bench <metal> <method> <format> <shared|private> <w> <h> <depth> [trials]")
    }
    let metalPath = args[1]
    let method = args[2]
    let fmtStr = args[3]
    let storageStr = args[4]
    let w = try req(Int(args[5]), "bad w")
    let h = try req(Int(args[6]), "bad h")
    let depth = try req(Int(args[7]), "bad depth")
    let trials = args.count >= 9 ? (Int(args[8]) ?? 30) : 30

    let (pixFmt, bpp, tol) = try parseFormat(fmtStr)
    let storageMode: MTLStorageMode = storageStr == "private" ? .private : .shared

    let device = try req(MTLCreateSystemDefaultDevice(), "Metal unavailable")
    let queue = try req(device.makeCommandQueue(), "queue unavailable")
    let source = try String(contentsOfFile: metalPath, encoding: .utf8)
    let opts = MTLCompileOptions()
    if #available(macOS 15.0, *) { opts.mathMode = .safe } else { opts.fastMathEnabled = false }
    let lib = try device.makeLibrary(source: source, options: opts)

    let fpBefore = currentPhysFootprint()

    // Allocate destination texture
    let outDesc = MTLTextureDescriptor.texture2DDescriptor(pixelFormat: pixFmt, width: w, height: h, mipmapped: false)
    outDesc.storageMode = storageMode
    outDesc.usage = [.shaderRead, .shaderWrite, .renderTarget]
    let outTex = try req(device.makeTexture(descriptor: outDesc), "outTex failed")

    // Compute tight group bounds per level
    var groupBounds = [(Int, Int, Int, Int)](repeating: (0, 0, w, h), count: depth)
    for l in stride(from: depth - 1, through: 0, by: -1) {
        let (bl, bu, br, bd, _) = rectSpec(w: w, h: h, l: l, top: false)
        let (tl, tu, tr, td, _) = rectSpec(w: w, h: h, l: l, top: true)
        var x0 = min(bl, tl), y0 = min(bu, tu), x1 = max(br, tr), y1 = max(bd, td)
        if l + 1 < depth {
            let cb = groupBounds[l + 1]
            x0 = min(x0, cb.0); y0 = min(y0, cb.1); x1 = max(x1, cb.2); y1 = max(y1, cb.3)
        }
        groupBounds[l] = (x0, y0, x1, y1)
    }

    // Scratch textures (at most 2, sized to tight max group bounds)
    var maxChildW = 1, maxChildH = 1
    let startIdx = method == "renderpass_multipass_opt" ? 0 : 1
    if depth > startIdx {
        for l in startIdx..<depth {
            let b = groupBounds[l]
            maxChildW = max(maxChildW, b.2 - b.0)
            maxChildH = max(maxChildH, b.3 - b.1)
        }
    }
    let needsScratch = (method == "compute_multipass_tight" && depth > 1) || (method == "renderpass_multipass_opt")
    let scratchCount = needsScratch ? (method == "renderpass_multipass_opt" ? min(2, depth) : min(2, depth - 1)) : 0
    var scratch = [MTLTexture]()
    var allocScratchBytes = 0
    if scratchCount > 0 {
        let sDesc = MTLTextureDescriptor.texture2DDescriptor(pixelFormat: pixFmt, width: w, height: h, mipmapped: false)
        // Note: for tight bounds we allocate exact maxChildW x maxChildH for renderpass_multipass_opt
        if method == "renderpass_multipass_opt" {
            sDesc.width = maxChildW
            sDesc.height = maxChildH
        }
        sDesc.storageMode = storageMode
        sDesc.usage = [.shaderRead, .shaderWrite, .renderTarget]
        for _ in 0..<scratchCount {
            let t = try req(device.makeTexture(descriptor: sDesc), "scratch failed")
            allocScratchBytes += t.allocatedSize
            scratch.append(t)
        }
    }
    let logicalScratchBytes = scratchCount == 0 ? 0 :
        (method == "renderpass_multipass_opt" ? scratchCount * maxChildW * maxChildH * bpp : scratchCount * w * h * bpp)

    // Pipelines
    let cpMultipass = try device.makeComputePipelineState(function: try req(lib.makeFunction(name: "compute_multipass_tight"), "missing fn"))
    let cpFused = try device.makeComputePipelineState(function: try req(lib.makeFunction(name: "compute_fused"), "missing fn"))

    let rpSolidDesc = MTLRenderPipelineDescriptor()
    rpSolidDesc.vertexFunction = lib.makeFunction(name: "vs_quad")
    rpSolidDesc.fragmentFunction = lib.makeFunction(name: "fs_solid")
    rpSolidDesc.colorAttachments[0].pixelFormat = pixFmt
    rpSolidDesc.colorAttachments[0].isBlendingEnabled = true
    rpSolidDesc.colorAttachments[0].sourceRGBBlendFactor = .one
    rpSolidDesc.colorAttachments[0].destinationRGBBlendFactor = .oneMinusSourceAlpha
    rpSolidDesc.colorAttachments[0].sourceAlphaBlendFactor = .one
    rpSolidDesc.colorAttachments[0].destinationAlphaBlendFactor = .oneMinusSourceAlpha
    let rpSolid = try device.makeRenderPipelineState(descriptor: rpSolidDesc)

    let rpBlitDesc = MTLRenderPipelineDescriptor()
    rpBlitDesc.vertexFunction = lib.makeFunction(name: "vs_quad")
    rpBlitDesc.fragmentFunction = lib.makeFunction(name: "fs_blit_opacity")
    rpBlitDesc.colorAttachments[0].pixelFormat = pixFmt
    rpBlitDesc.colorAttachments[0].isBlendingEnabled = true
    rpBlitDesc.colorAttachments[0].sourceRGBBlendFactor = .one
    rpBlitDesc.colorAttachments[0].destinationRGBBlendFactor = .oneMinusSourceAlpha
    rpBlitDesc.colorAttachments[0].sourceAlphaBlendFactor = .one
    rpBlitDesc.colorAttachments[0].destinationAlphaBlendFactor = .oneMinusSourceAlpha
    let rpBlit = try device.makeRenderPipelineState(descriptor: rpBlitDesc)

    let rpTileDesc = MTLRenderPipelineDescriptor()
    rpTileDesc.vertexFunction = lib.makeFunction(name: "vs_fullscreen")
    rpTileDesc.fragmentFunction = lib.makeFunction(name: "fs_tile_local_eval")
    rpTileDesc.colorAttachments[0].pixelFormat = pixFmt
    let rpTile = try device.makeRenderPipelineState(descriptor: rpTileDesc)

    let dummyDesc = MTLTextureDescriptor.texture2DDescriptor(pixelFormat: pixFmt, width: 1, height: 1, mipmapped: false)
    dummyDesc.storageMode = storageMode
    dummyDesc.usage = [.shaderRead]
    let dummy = try req(device.makeTexture(descriptor: dummyDesc), "dummy failed")

    func executeFrame() throws -> (Double, Double) {
        let t0 = DispatchTime.now().uptimeNanoseconds
        let cb = try req(queue.makeCommandBuffer(), "cb failed")

        if method == "compute_fused" {
            let enc = try req(cb.makeComputeCommandEncoder(), "enc failed")
            enc.setComputePipelineState(cpFused)
            enc.setTexture(outTex, index: 0)
            var p = Params(width: UInt32(w), height: UInt32(h), depth: UInt32(depth), level: 0, boundsX: 0, boundsY: 0, boundsW: UInt32(w), boundsH: UInt32(h))
            enc.setBytes(&p, length: MemoryLayout<Params>.stride, index: 0)
            let tw = cpFused.threadExecutionWidth
            let th = max(1, min(8, cpFused.maxTotalThreadsPerThreadgroup / tw))
            enc.dispatchThreads(MTLSize(width: w, height: h, depth: 1), threadsPerThreadgroup: MTLSize(width: tw, height: th, depth: 1))
            enc.endEncoding()
        } else if method == "compute_multipass_tight" {
            var prev = dummy
            for l in stride(from: depth - 1, through: 0, by: -1) {
                let dst = l == 0 ? outTex : scratch[(depth - 1 - l) % scratch.count]
                let b = l == 0 ? (0, 0, w, h) : groupBounds[l]
                let bw = b.2 - b.0, bh = b.3 - b.1
                let enc = try req(cb.makeComputeCommandEncoder(), "enc failed")
                enc.setComputePipelineState(cpMultipass)
                enc.setTexture(prev, index: 0)
                enc.setTexture(dst, index: 1)
                var p = Params(width: UInt32(w), height: UInt32(h), depth: UInt32(depth), level: UInt32(l),
                               boundsX: UInt32(b.0), boundsY: UInt32(b.1), boundsW: UInt32(bw), boundsH: UInt32(bh))
                enc.setBytes(&p, length: MemoryLayout<Params>.stride, index: 0)
                let tw = cpMultipass.threadExecutionWidth
                let th = max(1, min(8, cpMultipass.maxTotalThreadsPerThreadgroup / tw))
                enc.dispatchThreads(MTLSize(width: bw, height: bh, depth: 1), threadsPerThreadgroup: MTLSize(width: tw, height: th, depth: 1))
                enc.endEncoding()
                prev = dst
            }
        } else if method == "renderpass_multipass_opt" {
            var prev: MTLTexture? = nil
            var prevBounds = (0, 0, w, h)
            for l in stride(from: depth - 1, through: 0, by: -1) {
                let dst = scratch[(depth - 1 - l) % scratch.count]
                let b = groupBounds[l]
                let bw = b.2 - b.0, bh = b.3 - b.1
                let rpd = MTLRenderPassDescriptor()
                rpd.colorAttachments[0].texture = dst
                rpd.colorAttachments[0].loadAction = .clear
                rpd.colorAttachments[0].clearColor = MTLClearColorMake(0, 0, 0, 0)
                rpd.colorAttachments[0].storeAction = .store
                let enc = try req(cb.makeRenderCommandEncoder(descriptor: rpd), "rpe failed")
                enc.setScissorRect(MTLScissorRect(x: 0, y: 0, width: bw, height: bh))
                var p = Params(width: UInt32(w), height: UInt32(h), depth: UInt32(depth), level: UInt32(l),
                               boundsX: UInt32(b.0), boundsY: UInt32(b.1), boundsW: UInt32(dst.width), boundsH: UInt32(dst.height))
                let (bl, bu, br, bd, bc) = rectSpec(w: w, h: h, l: l, top: false)
                let (tl, tu, tr, td, tc) = rectSpec(w: w, h: h, l: l, top: true)

                enc.setRenderPipelineState(rpSolid)
                var uBot = RectUniforms(x: Float(bl - b.0), y: Float(bu - b.1), w: Float(br - bl), h: Float(bd - bu), color: bc)
                enc.setVertexBytes(&uBot, length: MemoryLayout<RectUniforms>.stride, index: 0)
                enc.setVertexBytes(&p, length: MemoryLayout<Params>.stride, index: 1)
                enc.setFragmentBytes(&uBot, length: MemoryLayout<RectUniforms>.stride, index: 0)
                enc.drawPrimitives(type: .triangleStrip, vertexStart: 0, vertexCount: 4)

                if let childTex = prev {
                    let childOp = Float(0.55 + 0.1 * Float((l + 1) % 4))
                    enc.setRenderPipelineState(rpBlit)
                    // Note: childTex has size dst.width x dst.height, with valid content in [0..cw, 0..ch].
                    let cw = prevBounds.2 - prevBounds.0, ch = prevBounds.3 - prevBounds.1
                    var uChild = RectUniforms(x: Float(prevBounds.0 - b.0), y: Float(prevBounds.1 - b.1),
                                              w: Float(childTex.width), h: Float(childTex.height),
                                              color: SIMD4<Float>(0, 0, 0, childOp))
                    enc.setScissorRect(MTLScissorRect(x: prevBounds.0 - b.0, y: prevBounds.1 - b.1, width: cw, height: ch))
                    enc.setVertexBytes(&uChild, length: MemoryLayout<RectUniforms>.stride, index: 0)
                    enc.setVertexBytes(&p, length: MemoryLayout<Params>.stride, index: 1)
                    enc.setFragmentTexture(childTex, index: 0)
                    enc.setFragmentBytes(&uChild, length: MemoryLayout<RectUniforms>.stride, index: 0)
                    enc.drawPrimitives(type: .triangleStrip, vertexStart: 0, vertexCount: 4)
                    enc.setScissorRect(MTLScissorRect(x: 0, y: 0, width: bw, height: bh))
                }

                enc.setRenderPipelineState(rpSolid)
                var uTop = RectUniforms(x: Float(tl - b.0), y: Float(tu - b.1), w: Float(tr - tl), h: Float(td - tu), color: tc)
                enc.setVertexBytes(&uTop, length: MemoryLayout<RectUniforms>.stride, index: 0)
                enc.setVertexBytes(&p, length: MemoryLayout<Params>.stride, index: 1)
                enc.setFragmentBytes(&uTop, length: MemoryLayout<RectUniforms>.stride, index: 0)
                enc.drawPrimitives(type: .triangleStrip, vertexStart: 0, vertexCount: 4)

                enc.endEncoding()
                prev = dst
                prevBounds = b
            }
            if let rootTex = prev {
                let rpd = MTLRenderPassDescriptor()
                rpd.colorAttachments[0].texture = outTex
                rpd.colorAttachments[0].loadAction = .clear
                rpd.colorAttachments[0].clearColor = MTLClearColorMake(1, 1, 1, 1)
                rpd.colorAttachments[0].storeAction = .store
                let enc = try req(cb.makeRenderCommandEncoder(descriptor: rpd), "rpe final failed")
                var p = Params(width: UInt32(w), height: UInt32(h), depth: UInt32(depth), level: 0, boundsX: 0, boundsY: 0, boundsW: UInt32(w), boundsH: UInt32(h))
                enc.setRenderPipelineState(rpBlit)
                let rw = groupBounds[0].2 - groupBounds[0].0
                let rh = groupBounds[0].3 - groupBounds[0].1
                var uRoot = RectUniforms(x: Float(groupBounds[0].0), y: Float(groupBounds[0].1), w: Float(rootTex.width), h: Float(rootTex.height), color: SIMD4<Float>(0, 0, 0, 0.55))
                enc.setScissorRect(MTLScissorRect(x: groupBounds[0].0, y: groupBounds[0].1, width: rw, height: rh))
                enc.setVertexBytes(&uRoot, length: MemoryLayout<RectUniforms>.stride, index: 0)
                enc.setVertexBytes(&p, length: MemoryLayout<Params>.stride, index: 1)
                enc.setFragmentTexture(rootTex, index: 0)
                enc.setFragmentBytes(&uRoot, length: MemoryLayout<RectUniforms>.stride, index: 0)
                enc.drawPrimitives(type: .triangleStrip, vertexStart: 0, vertexCount: 4)
                enc.endEncoding()
            }
        } else if method == "tile_local_renderpass" {
            let rpd = MTLRenderPassDescriptor()
            rpd.colorAttachments[0].texture = outTex
            rpd.colorAttachments[0].loadAction = .dontCare
            rpd.colorAttachments[0].storeAction = .store
            let enc = try req(cb.makeRenderCommandEncoder(descriptor: rpd), "rpe failed")
            enc.setRenderPipelineState(rpTile)
            var p = Params(width: UInt32(w), height: UInt32(h), depth: UInt32(depth), level: 0, boundsX: 0, boundsY: 0, boundsW: UInt32(w), boundsH: UInt32(h))
            enc.setVertexBytes(&p, length: MemoryLayout<Params>.stride, index: 0)
            enc.setFragmentBytes(&p, length: MemoryLayout<Params>.stride, index: 0)
            enc.drawPrimitives(type: .triangleStrip, vertexStart: 0, vertexCount: 4)
            enc.endEncoding()
        } else {
            throw BenchError.msg("unknown method: \(method)")
        }

        cb.commit()
        cb.waitUntilCompleted()
        guard cb.status == .completed else { throw BenchError.msg("GPU failed: \(String(describing: cb.error))") }
        let wall = Double(DispatchTime.now().uptimeNanoseconds - t0) / 1e6
        let gpu = (cb.gpuEndTime - cb.gpuStartTime) * 1000.0
        return (gpu, wall)
    }

    func readbackPixel(_ x: Int, _ y: Int) throws -> SIMD4<Float> {
        let readTex: MTLTexture
        if storageMode == .private {
            let stDesc = MTLTextureDescriptor.texture2DDescriptor(pixelFormat: pixFmt, width: 1, height: 1, mipmapped: false)
            stDesc.storageMode = .shared
            let st = try req(device.makeTexture(descriptor: stDesc), "staging failed")
            let cb = try req(queue.makeCommandBuffer(), "cb failed")
            let bl = try req(cb.makeBlitCommandEncoder(), "blit failed")
            bl.copy(from: outTex, sourceSlice: 0, sourceLevel: 0, sourceOrigin: MTLOrigin(x: x, y: y, z: 0), sourceSize: MTLSize(width: 1, height: 1, depth: 1),
                    to: st, destinationSlice: 0, destinationLevel: 0, destinationOrigin: MTLOrigin(x: 0, y: 0, z: 0))
            bl.endEncoding()
            cb.commit(); cb.waitUntilCompleted()
            readTex = st
        } else {
            readTex = outTex
        }
        let origin = storageMode == .private ? MTLOrigin(x: 0, y: 0, z: 0) : MTLOrigin(x: x, y: y, z: 0)
        if pixFmt == .rgba32Float {
            var px = [Float](repeating: 0, count: 4)
            px.withUnsafeMutableBytes { readTex.getBytes($0.baseAddress!, bytesPerRow: 16, from: MTLRegion(origin: origin, size: MTLSize(width: 1, height: 1, depth: 1)), mipmapLevel: 0) }
            return SIMD4<Float>(px[0], px[1], px[2], px[3])
        } else if pixFmt == .rgba16Float {
            var px = [Float16](repeating: 0, count: 4)
            px.withUnsafeMutableBytes { readTex.getBytes($0.baseAddress!, bytesPerRow: 8, from: MTLRegion(origin: origin, size: MTLSize(width: 1, height: 1, depth: 1)), mipmapLevel: 0) }
            return SIMD4<Float>(Float(px[0]), Float(px[1]), Float(px[2]), Float(px[3]))
        } else {
            var px = [UInt8](repeating: 0, count: 4)
            px.withUnsafeMutableBytes { readTex.getBytes($0.baseAddress!, bytesPerRow: 4, from: MTLRegion(origin: origin, size: MTLSize(width: 1, height: 1, depth: 1)), mipmapLevel: 0) }
            return SIMD4<Float>(Float(px[0])/255.0, Float(px[1])/255.0, Float(px[2])/255.0, Float(px[3])/255.0)
        }
    }

    // 1. Validate correctness against independent CPU scalar oracle
    _ = try executeFrame()
    var maxErr: Float = 0
    for n in 0..<65 {
        let x = (n * 197 + 13) % w
        let y = (n * 113 + 17) % h
        let gpuPx = try readbackPixel(x, y)
        let refPx = cpuEval(x: x, y: y, w: w, h: h, depth: depth)
        for k in 0..<4 { maxErr = max(maxErr, abs(gpuPx[k] - refPx[k])) }
    }
    guard maxErr <= tol else {
        throw BenchError.msg("CPU parity failed for \(method) \(fmtStr) d=\(depth): maxErr=\(maxErr) > tol=\(tol)")
    }

    // 2. Warm-up (6 frames)
    for _ in 0..<6 { _ = try executeFrame() }

    // 3. Measured trials
    var rows = [Row]()
    for t in 0..<trials {
        let (gpu, wall) = try autoreleasepool { try executeFrame() }
        let fpAfter = currentPhysFootprint()
        rows.append(Row(method: method, format: fmtStr, storage: storageStr,
                        width: w, height: h, depth: depth, trial: t,
                        gpuMs: gpu, wallMs: wall,
                        logicalScratchBytes: logicalScratchBytes,
                        allocatedScratchBytes: allocScratchBytes,
                        physFootprintBeforeBytes: fpBefore,
                        physFootprintAfterBytes: fpAfter,
                        maxCpuError: maxErr))
    }

    let enc = JSONEncoder()
    enc.outputFormatting = [.prettyPrinted, .sortedKeys]
    FileHandle.standardOutput.write(try enc.encode(rows))
    FileHandle.standardOutput.write(Data("\n".utf8))
}

do { try run() } catch {
    FileHandle.standardError.write(Data("ERROR: \(error)\n".utf8))
    exit(1)
}
