// A Web Serial double. Responses arrive split, including escaped delimiters.
(() => {
    let rx, kind, end, mtu=512;
    const table=Array.from({length:256},(_,v)=>{
        for(let j=0;j<8;j++) v=v&1?(v>>>1)^0xedb88320:v>>>1;
        return v;
    });
    function crc(b) {
        let c=0xffffffff;
        for(const v of b)c=table[(c^v)&255]^(c>>>8);
        return (c^0xffffffff)>>>0;
    }
    const le=x=>[x&255,(x>>>8)&255,(x>>>16)&255,x>>>24];
    const sizes=[0,512,4096];
    const check=v=>{if(!v)throw Error('Invalid DFU request')};
    const info={usbVendorId:0x1915,usbProductId:0x521f};
    window.mock={mode:'ok',writes:0,exec:0,closed:0,opens:0,requested:0,bytes:[[],[],[]]};
    const m=window.mock;
    function handle(raw) {
        check(raw.at(-1)===192 && raw.length<=mtu);
        const buf=[];
        for(let j=0;j<raw.length-1;j++){
            let v=raw[j];
            if(v===219){v=raw[++j];check([220,221].includes(v));v=v===220?192:219}
            buf.push(v);
        }
        const [op,...p]=buf;
        m.writes++;
        let result=[];
        if(op===9)result=p;
        else if(op===2)check(p.length===2 && p[0]===0 && p[1]===0);
        else if(op===7)result=le(mtu).slice(0,2);
        else if(op===6){
            kind=p[0];
            const b=m.bytes[kind];
            if(b.length%sizes[kind])end=b.length-b.length%sizes[kind]+sizes[kind];
            result=[...le(sizes[kind]),...le(b.length),...le(crc(b))];
        }else if(op===1){
            check(p[0]===kind && !end);
            const n=new DataView(Uint8Array.from(p).buffer).getUint32(1,true);
            check(n>0 && n<=sizes[kind]);end=m.bytes[kind].length+n;
        }else if(op===8){
            check(end && m.bytes[kind].length+p.length<=end);
            m.bytes[kind].push(...p);
            if(m.mode==='lost' && kind===2)rx.close();
            return;
        }else if(op===3){
            const b=m.bytes[kind];
            result=[...le(b.length),...le(crc(b)+(m.mode==='crc'&&kind===2?1:0))];
        }else if(op===4){
            check(m.bytes[kind].length===end);
            end=0;m.exec++;
        }else throw Error('Unknown opcode');
        const reply=[96,op,m.mode==='reject'?4:1,...result];
        const wire=reply.flatMap(v=>v===192?[219,220]:v===219?[219,221]:[v]);
        rx.enqueue(Uint8Array.from(wire.slice(0,3)));
        rx.enqueue(Uint8Array.from([...wire.slice(3),192]));
    }
    const port={
        getInfo:()=>m.mode==='wrong'?{}:info,
        async open(o){
            check(o.baudRate===115200);m.opens++;
            this.readable=new ReadableStream({start(c){rx=c}});
            this.writable=new WritableStream({write:handle});
        },
        async setSignals(s){check(s.dataTerminalReady)},
        async close(){check(!this.readable.locked && !this.writable.locked);m.closed++}
    };
    Object.defineProperty(navigator,'serial',{value:{requestPort:async options=>{
        m.requested++;
        check(JSON.stringify(options.filters)==JSON.stringify([info]));
        if(m.mode==='cancel')throw new DOMException('Canceled','NotFoundError');
        return port;
    }}});
})();
