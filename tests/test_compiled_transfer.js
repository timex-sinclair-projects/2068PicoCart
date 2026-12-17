const fs=require('fs'),vm=require('vm'),assert=require('assert'),path=require('path');
const context={};vm.runInNewContext(fs.readFileSync(path.join(process.env.TSRUN_PATH||path.resolve('..','TSRun'),'z80.js'),'utf8').replace(/^export /gm,'')+'\nthis.api={createZ80,runZ80}',context);const {createZ80,runZ80}=context.api;
const sym={};for(const m of fs.readFileSync('build/picocart-client.sym','utf8').matchAll(/(\w+)\s+EQU\s+0?([0-9A-F]+)H/g))sym[m[1]]=parseInt(m[2],16);
function execute(kind,mode){
 const ram=new Uint8Array(65536),dock=new Uint8Array(65536);ram.set(fs.readFileSync('build/picocart-client.bin'),0xc000);
 const expected=fs.readFileSync(`build/compiled-${kind}.frame`);dock.set(fs.readFileSync(`build/compiled-${kind}.bin`));
 if(kind==='unchanged'||kind==='delta'){const previous=fs.readFileSync('build/compiled-full.frame');ram.set(previous.subarray(0,6144),0x4000);ram.set(previous.subarray(6144),0x6000);}
 let hsr=0x30,writes=0;dock[0xb107]=4;
 if(mode!=='compiled'){
  dock.set(expected.subarray(0,6144),0x8000);dock.set(expected.subarray(6144),0x9800);dock[0xb107]=mode==='spans'?1:0;
  for(let row=0;row<192;row++){dock[0xb200+row*2]=0;dock[0xb201+row*2]=32;}
 }
 const bus={read:a=>hsr&(1<<(a>>13))?dock[a]:ram[a],write:(a,v)=>{if(hsr&(1<<(a>>13)))dock[a]=v;else{ram[a]=v;if(a>=0x4000&&a<0x7800)writes++;}},ioRead:()=>255,ioWrite:(p,v)=>{if((p&255)===0xf4)hsr=v;}};
 if(mode==='unrolled'){
  const code=[];for(const [src,dst] of [[0x8000,0x4000],[0x9800,0x6000]]){
   code.push(0x21,src&255,src>>8,0x11,dst&255,dst>>8,0x01,0,24);const loop=0xd000+code.length;
   for(let i=0;i<32;i++)code.push(0xed,0xa0);code.push(0xea,loop&255,loop>>8);
  }code.push(0xc9);ram.set(code,0xd000);
 }
 const cpu=createZ80();cpu.pc=mode==='unrolled'?0xd000:sym.copy_frame;cpu.sp=0xe800;ram[0xe800]=0;ram[0xe801]=0x7b;cpu.iff1=cpu.iff2=1;
 const clock={tstates:0,stepAdded:0};while(cpu.pc!==0x7b00&&clock.tstates<1000000)runZ80(cpu,bus,4,clock);
 if(cpu.pc!==0x7b00)console.log({pc:cpu.pc.toString(16),sp:cpu.sp.toString(16),hsr,storedsp:ram[sym.compiled_sp]|ram[sym.compiled_sp+1]<<8,clock});
 assert.equal(cpu.pc,0x7b00);assert.equal(cpu.sp,0xe802);assert.equal(hsr,0x30);
 assert.deepEqual(Buffer.from(ram.slice(0x4000,0x5800)),expected.subarray(0,6144));assert.deepEqual(Buffer.from(ram.slice(0x6000,0x7800)),expected.subarray(6144));
 if(kind==='unchanged'&&mode==='compiled')assert.equal(writes,0);
 console.log(kind,mode,clock.tstates,'T-states', (clock.tstates/3528).toFixed(2),'ms',writes,'screen writes');return clock.tstates;
}
const baseline=execute('full','ldir');execute('full','unrolled');execute('full','spans');const fast=execute('full','compiled');assert(fast<baseline);
execute('unchanged','compiled');execute('delta','compiled');execute('random','compiled');execute('solid','compiled');
console.log('Actual Z80 compiled PUSH, changed spans, complete planes, delta output, SP/F4 restoration and timing: PASS');
