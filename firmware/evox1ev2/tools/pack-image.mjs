import { readFile, writeFile } from 'node:fs/promises';
import { pathToFileURL } from 'node:url';

export function crc32(data) {
  let crc=0xffffffff;
  for(const byte of data) { crc^=byte;for(let i=0;i<8;i++) crc=(crc>>>1)^((-(crc&1))&0xedb88320); }
  return (~crc)>>>0;
}
export function pack(data) {
  if(!data.length || data.length>1020*1024) throw new Error('Image size outside flash slot');
  const image=Buffer.alloc(Math.ceil(data.length/256)*256,0xff);data.copy(image);
  return {image,size:image.length,crc:crc32(image)};
}
export function validateUpdate(data) {
  if(data.length<4096) throw new Error('Firmware is smaller than its metadata sector');
  for(let i=0;i+28<=4096;i+=4) {
    if(data.readUInt32LE(i)===0xffffded3 && data.readUInt32LE(i+4)===0x90210142 &&
       data.readUInt32LE(i+24)===0xab123579 && i%256+28<=256) return i;
  }
  throw new Error('Expected SDK 2.3.1 ARM Secure RP2350 TBYB image; factory images cannot be SPI updates');
}
async function main() {
  const [input,output,header,version]=process.argv.slice(2);
  if(!input || !output || !header || !/^0x[0-9a-f]{1,8}$/i.test(version||'')) throw new Error('Usage: node pack-image.mjs input.bin output.bin firmware-image.h 0x00010001');
  const data=await readFile(input);validateUpdate(data);
  const result=pack(data);
  await writeFile(output,result.image);
  await writeFile(header,`#pragma once\n#define EVO_UPDATE_SIZE ${result.size}u\n#define EVO_UPDATE_CRC 0x${result.crc.toString(16)}u\n#define EVO_UPDATE_VERSION ${version}u\n`);
  console.log(JSON.stringify({size:result.size,crc:result.crc,version},null,2));
}
if(process.argv[1] && import.meta.url===pathToFileURL(process.argv[1]).href) main().catch(e=>{console.error(e.message);process.exitCode=1;});
