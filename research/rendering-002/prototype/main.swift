import Foundation
import Metal

struct Params { var width: UInt32; var height: UInt32; var depth: UInt32; var level: UInt32 }
struct Row: Codable { let width: Int; let height: Int; let depth: Int; let trial: Int; let order: Int; let method: String; let gpuMs: Double; let wallMs: Double; let logicalScratchBytes: Int }
enum ExperimentError: Error { case failure(String) }
func require<T>(_ v: T?, _ message: String) throws -> T { guard let v = v else { throw ExperimentError.failure(message) }; return v }
func run() throws {
    let args = CommandLine.arguments
    guard args.count == 5 || args.count == 6, let w = Int(args[2]), let h = Int(args[3]), let depth = Int(args[4]), w > 0, h > 0, w <= 4096, h <= 4096, depth > 0, depth <= 128 else {
        throw ExperimentError.failure("usage: ./scc scc.metal WIDTH HEIGHT DEPTH [TRIALS]")
    }
    let trials = args.count == 6 ? (Int(args[5]) ?? 0) : 30
    guard trials >= 10 && trials <= 1000 else { throw ExperimentError.failure("TRIALS must be 10...1000") }
    let device = try require(MTLCreateSystemDefaultDevice(), "Metal unavailable")
    let queue = try require(device.makeCommandQueue(), "queue unavailable")
    let source = try String(contentsOfFile: args[1], encoding: .utf8)
    let opts = MTLCompileOptions(); opts.fastMathEnabled = false
    let lib = try device.makeLibrary(source: source, options: opts)
    let mp = try device.makeComputePipelineState(function: try require(lib.makeFunction(name:"multipass"), "missing multipass"))
    let fp = try device.makeComputePipelineState(function: try require(lib.makeFunction(name:"fused"), "missing fused"))
    let desc = MTLTextureDescriptor.texture2DDescriptor(pixelFormat: .rgba32Float, width: w, height: h, mipmapped: false)
    desc.storageMode = .shared; desc.usage = [.shaderRead,.shaderWrite]
    func tex() throws -> MTLTexture { try require(device.makeTexture(descriptor:desc), "texture allocation failed") }
    let outM = try tex(), outF = try tex()
    // The baseline reuses at most two full-size intermediates, not one per group.
    let scratch = try (0..<min(2,max(0,depth-1))).map { _ in try tex() }
    let dummyDesc = MTLTextureDescriptor.texture2DDescriptor(pixelFormat:.rgba32Float,width:1,height:1,mipmapped:false)
    dummyDesc.storageMode = .shared; dummyDesc.usage = [.shaderRead]
    let dummy = try require(device.makeTexture(descriptor:dummyDesc), "dummy allocation failed")
    let scratchBytes = scratch.count*w*h*16
    func dispatch(_ cb: MTLCommandBuffer, _ pipeline: MTLComputePipelineState, _ textures: [MTLTexture], _ level: Int) throws {
        let enc = try require(cb.makeComputeCommandEncoder(), "encoder unavailable")
        enc.setComputePipelineState(pipeline)
        for (i,t) in textures.enumerated() { enc.setTexture(t,index:i) }
        var params = Params(width:UInt32(w),height:UInt32(h),depth:UInt32(depth),level:UInt32(level))
        enc.setBytes(&params,length:MemoryLayout<Params>.stride,index:0)
        let tw = pipeline.threadExecutionWidth
        let th = max(1,min(8,pipeline.maxTotalThreadsPerThreadgroup/tw))
        enc.dispatchThreads(MTLSize(width:w,height:h,depth:1),threadsPerThreadgroup:MTLSize(width:tw,height:th,depth:1))
        enc.endEncoding()
    }
    func execute(_ isFused: Bool) throws -> (Double,Double) {
        let t0 = DispatchTime.now().uptimeNanoseconds
        let cb = try require(queue.makeCommandBuffer(), "command buffer unavailable")
        if isFused { try dispatch(cb,fp,[outF],0) }
        else {
            var prev = dummy
            for l in stride(from:depth-1,through:0,by:-1) {
                let dst = l == 0 ? outM : scratch[(depth-1-l)%scratch.count]
                try dispatch(cb,mp,[prev,dst],l); prev = dst
            }
        }
        cb.commit(); cb.waitUntilCompleted()
        guard cb.status == .completed else { throw ExperimentError.failure("GPU execution failed: \(String(describing:cb.error))") }
        let wall = Double(DispatchTime.now().uptimeNanoseconds-t0)/1e6
        let gpu = (cb.gpuEndTime-cb.gpuStartTime)*1000
        guard gpu.isFinite && gpu>0 else { throw ExperimentError.failure("GPU timestamps unavailable") }
        return (gpu,wall)
    }
    func pixels(_ texture: MTLTexture) -> [Float] {
        var data = [Float](repeating:0,count:w*h*4)
        data.withUnsafeMutableBytes { b in texture.getBytes(b.baseAddress!,bytesPerRow:w*16,from:MTLRegionMake2D(0,0,w,h),mipmapLevel:0) }
        return data
    }
    // Validate all channels before accepting any timing samples.
    _ = try execute(false); _ = try execute(true)
    let a = pixels(outM), b = pixels(outF)
    var maxError: Float = 0
    for i in a.indices { guard a[i].isFinite && b[i].isFinite else { throw ExperimentError.failure("non-finite pixel") }; maxError = max(maxError,abs(a[i]-b[i])) }
    guard maxError <= 0.00002 else { throw ExperimentError.failure("pixel parity failed: \(maxError)") }
    // Independent CPU scalar reference at deterministic positions, separate from GPU shader.
    typealias Color = SIMD4<Float>
    func over(_ s:Color,_ d:Color)->Color { s+d*(1-s.w) }
    func rect(_ x:Int,_ y:Int,_ l:Int,_ top:Bool)->Color {
        let k=l*17+(top ? 31:0), left=(k%13)*w/40, upper=((k*3)%11)*h/40
        if x<left || x>=min(w,left+w*(top ? 5:7)/8) || y<upper || y>=min(h,upper+h*(top ? 6:7)/8) { return .zero }
        let alpha:Float=top ? 0.75:0.625
        return Color(Float((k+1)%7)/6*alpha,Float((k+3)%11)/10*alpha,Float((k+5)%13)/12*alpha,alpha)
    }
    var refError:Float=0
    for n in 0..<257 {
        let x=(n*197+13)%w, y=(n*113+17)%h
        var c=Color.zero
        for l in stride(from:depth-1,through:0,by:-1) { c=over(rect(x,y,l,true),over(c,rect(x,y,l,false)))*(0.55+0.1*Float(l%4)) }
        c=over(c,Color(repeating:1))
        for k in 0..<4 { refError=max(refError,abs(c[k]-a[(y*w+x)*4+k]),abs(c[k]-b[(y*w+x)*4+k])) }
    }
    guard refError <= 0.00002 else { throw ExperimentError.failure("CPU oracle mismatch: \(refError)") }
    // Rotate order on every pair, balance first/second positions; no parallel GPU work.
    for n in 0..<6 { _ = try execute(n%2==0); _ = try execute(n%2 != 0) }
    var rows=[Row]()
    for n in 0..<trials { for order in 0..<2 {
        let isFused=(n+order)%2==1
        let (gpu,wall)=try autoreleasepool { try execute(isFused) }
        rows.append(Row(width:w,height:h,depth:depth,trial:n,order:order,method:isFused ? "fused":"multipass",gpuMs:gpu,wallMs:wall,logicalScratchBytes:isFused ? 0:scratchBytes))
    } }
    // Repeat parity after timing so failures cannot masquerade as performance.
    let am=pixels(outM), bf=pixels(outF)
    guard zip(am,bf).allSatisfy({ $0.0.isFinite && $0.1.isFinite && abs($0.0-$0.1)<=0.00002 }) else { throw ExperimentError.failure("post-run parity failed") }
    let meta="device=\(device.name); rgba32Float; maxError=\(maxError); cpuRefError=\(refError); scratchLogicalBytes=\(scratchBytes); physicalMemoryNotMeasured"
    FileHandle.standardError.write(Data((meta+"\n").utf8))
    let enc=JSONEncoder(); enc.outputFormatting=[.prettyPrinted,.sortedKeys]
    FileHandle.standardOutput.write(try enc.encode(rows)); FileHandle.standardOutput.write(Data("\n".utf8))
}
do { try run() } catch { FileHandle.standardError.write(Data(("ERROR: \(error)\n").utf8)); exit(1) }
