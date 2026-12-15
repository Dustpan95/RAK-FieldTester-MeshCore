// Nordic Secure DFU over SLIP. Only used with a user-selected bootloader port.
'use strict';
const requireDfu = (ok, reason) => {if (!ok) throw new Error(reason)};
function checksum(bytes, previous=0) {
    let c=~previous;
    for(const v of bytes) {
        c^=v;
        for(let i=0;i<8;i++) c=(c>>>1)^((c&1)?0xedb88320:0);
    }
    return (~c)>>>0;
}
const word = n => [n&255,n>>>8&255,n>>>16&255,n>>>24];
const uint = (p,i) => (p[i]|p[i+1]<<8|p[i+2]<<16|p[i+3]<<24)>>>0;
function slip(bytes) {
    const out=[];
    for(const v of bytes) {
        if(v===192) out.push(219,220);
        else if(v===219) out.push(219,221);
        else out.push(v);
    }
    return Uint8Array.from([...out,192]);
}
async function limit(promise,ms=8000) {
    let timer;
    try {
        return await Promise.race([promise,new Promise((_,reject)=>{
            timer=setTimeout(()=>reject(Error('No USB response. Check DFU mode.')),ms);
        })]);
    } finally {clearTimeout(timer)}
}
class Nordic {
    constructor(reader,writer,progress) {
        this.reader=reader;this.writer=writer;this.progress=progress;
        this.buffer=[];this.received=0;
    }
    async reply() {
        const bytes=[];
        let escaped=false;
        for(;;) {
            if(!this.buffer.length) {
                const {value,done}=await this.reader.read();
                requireDfu(!done && value && value.length<=8192,'USB disconnected.');
                this.buffer=Array.from(value).reverse();
            }
            const v=this.buffer.pop();
            requireDfu(++this.received<1000000 && bytes.length<128,'Oversized bootloader reply.');
            if(escaped) {
                requireDfu(v===220||v===221,'Invalid serial escape.');
                bytes.push(v===220?192:219);
                escaped=false;
            } else if(v===219) escaped=true;
            else if(v===192) {if(bytes.length)return bytes}
            else bytes.push(v);
        }
    }
    async command(op,data=[],size=0) {
        await limit(this.writer.write(slip([op,...data])));
        if(op===8)return;
        const r=await limit(this.reply());
        requireDfu(r[0]===96 && r[1]===op,'Unexpected DFU reply.');
        requireDfu(r[2]===1,'Bootloader rejected command '+op+' (code '+r[2]+').');
        requireDfu(r.length===size+3,'Invalid DFU response length.');
        return r.slice(3);
    }
    async transfer(init,app) {
        const ping=await this.command(9,[1],1);
        requireDfu(ping[0]===1,'DFU ping mismatch.');
        await this.command(2,[0,0]);
        const m=await this.command(7,[],2);
        const mtu=m[0]+256*m[1];
        requireDfu(mtu>=16,'Unsupported serial MTU.');
        this.chunk=Math.min(512,Math.floor((mtu-1)/2)-1);
        await this.object(1,init);
        await this.object(2,app);
    }
    async object(kind,data) {
        const select=await this.command(6,[kind],12);
        const max=uint(select,0);
        let offset=uint(select,4),crc=uint(select,8);
        requireDfu(max>0 && max<=65536 && (kind!==1 || data.length<=max),'Invalid DFU object size.');
        if(kind===1 && (offset>data.length || crc!==checksum(data.subarray(0,offset)))) {
            // The bootloader can still report the previous application's init packet.
            offset=crc=0;
        }
        requireDfu(offset<=data.length && crc===checksum(data.subarray(0,offset)),
                   'Partial firmware differs. Stop and use the matching package.');
        if(offset && (offset===data.length || offset%max===0)) {
            await this.command(4);
            if(kind===2)this.progress(offset);
        }
        while(offset<data.length) {
            const used=offset%max, end=Math.min(offset+max-used,data.length);
            if(!used)await this.command(1,[kind,...word(end-offset)]);
            while(offset<end) {
                const section=data.subarray(offset,Math.min(offset+this.chunk,end));
                await this.command(8,section);
                crc=checksum(section,crc);
                offset+=section.length;
            }
            const check=await this.command(3,[],8);
            requireDfu(uint(check,0)===offset && uint(check,4)===crc,'Data check failed. Object was not committed.');
            await this.command(4);
            if(kind===2)this.progress(offset);
        }
    }
}
