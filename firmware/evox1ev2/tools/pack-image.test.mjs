import test from 'node:test';
import assert from 'node:assert/strict';
import { crc32,pack,validateUpdate } from './pack-image.mjs';
test('IEEE CRC32 standard check value',()=>assert.equal(crc32(Buffer.from('123456789')),0xcbf43926));
test('pad to flash page without changing payload',()=>{
  const input=Buffer.from([1,2,3]);const p=pack(input);
  assert.equal(p.size,256);assert.deepEqual(p.image.subarray(0,3),input);
  assert.ok(p.image.subarray(3).every(x=>x===255));assert.equal(p.crc,crc32(p.image));
});
test('slot boundaries and exact pages',()=>{
  assert.throws(()=>pack(Buffer.alloc(0)));assert.throws(()=>pack(Buffer.alloc(1020*1024+1)));
  assert.equal(pack(Buffer.alloc(256)).size,256);assert.equal(pack(Buffer.alloc(1020*1024)).size,1020*1024);
});
test('reject factory images and accept expected trial-boot metadata',()=>{
  const image=Buffer.alloc(4096,255),offset=312;
  image.writeUInt32LE(0xffffded3,offset);image.writeUInt32LE(0x10210142,offset+4);image.writeUInt32LE(0xab123579,offset+24);
  assert.throws(()=>validateUpdate(image),/TBYB/);
  image.writeUInt32LE(0x90210142,offset+4);assert.equal(validateUpdate(image),offset);
  image[offset+24]^=1;assert.throws(()=>validateUpdate(image));
  assert.throws(()=>validateUpdate(Buffer.alloc(256)));
});
