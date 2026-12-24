import { readFile,writeFile } from 'node:fs/promises';
const [tableFile,appFile,output]=process.argv.slice(2);
if(!tableFile || !appFile || !output) throw new Error('Usage: node factory-image.mjs partitions.bin factory-app.bin factory-flash.bin');
const [table,app]=await Promise.all([readFile(tableFile),readFile(appFile)]);
if(!table.length || table.length>4096 || !app.length || app.length>1020*1024) throw new Error('Invalid partition table or application size');
const image=Buffer.alloc(2*1024*1024,0xff);table.copy(image);app.copy(image,4096);
await writeFile(output,image);
console.log(`Wrote ${image.length} bytes: table at 0, factory application at 0x1000; B blank.`);
