"""Verify the test runner's failure-only capture in one hidden child process."""
from pathlib import Path
import argparse,hashlib,json,re,shutil,struct,subprocess,time

parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--executable',type=Path,required=True)
parser.add_argument('--expected-sha256',required=True)
parser.add_argument('--output',type=Path,required=True)
args=parser.parse_args()
executable=args.executable.resolve();args.output=args.output.resolve();args.output.mkdir(parents=True,exist_ok=True)
assert hashlib.sha256(executable.read_bytes()).hexdigest()==args.expected_sha256,'Unverified executable'
receipt_path=args.output/'receipt.json'
assert not receipt_path.exists(),'The self-test already has a receipt'
started=time.monotonic()
with (args.output/'child.log').open('wb') as output:
    child=subprocess.Popen([str(executable),'--termination-capture-proof'],stdout=output,stderr=subprocess.STDOUT,
                           creationflags=subprocess.CREATE_NO_WINDOW)
    receipt={'pid':child.pid,'executable_sha256':args.expected_sha256,'expected_exit':86,'certified':False}
    try:receipt['exit']=child.wait(timeout=45)
    except subprocess.TimeoutExpired:
        child.kill();child.wait();receipt['exit']='watchdog'
receipt['seconds']=time.monotonic()-started
try:
    text=(args.output/'child.log').read_text(encoding='utf-8',errors='replace')
    assert receipt['exit']==86,'Unexpected child exit'
    assert 'TERMINATION_EXCEPTION DCL termination capture proof' in text
    assert 'TERMINATE_ACTIVITY shows=0 popup_shows=0 process_host_shows=0 foreground_taken=0' in text
    assert re.search(r'TERMINATE_FRAME .*symbol=\[.*TerminationProofThrowSite',text),'Throw site absent from stack'
    context=re.search(r'TERMINATE_CONTEXT pid=(\d+) tid=(\d+) pc=([0-9A-Fa-f]+) proof=1 noexcept_unwound=0',text)
    assert context and int(context[1])==child.pid,'Noexcept frame unwound or context missing'
    dump_line=re.search(r'TERMINATE_DUMP success=1 error=0 file=\[(.+)\]',text)
    assert dump_line,'No minidump'
    dump=Path(dump_line[1]);data=dump.read_bytes()
    assert data[:4]==b'MDMP'
    count,directory=struct.unpack_from('<II',data,8)
    exceptions=[]
    for index in range(count):
        kind,size,offset=struct.unpack_from('<III',data,directory+12*index)
        if kind==6:
            assert size>=168
            thread=struct.unpack_from('<I',data,offset)[0]
            context_size,context_offset=struct.unpack_from('<II',data,offset+160)
            assert context_size>=256
            pc=struct.unpack_from('<Q',data,context_offset+248)[0]
            exceptions.append((thread,pc))
    assert exceptions==[(int(context[2]),int(context[3],16))],'Dump lacks the captured failing-thread context'
    retained=args.output/'expected-termination.dmp';shutil.copy2(dump,retained)
    shutil.copy2(dump.with_suffix('.txt'),args.output/'expected-termination.txt')
    receipt.update(certified=True,throw_site_in_stack=True,noexcept_unwound=False,
                   dump=str(retained),original_dump=str(dump),dump_sha256=hashlib.sha256(data).hexdigest(),dump_exception_context=exceptions)
finally:
    pending=receipt_path.with_suffix('.pending')
    pending.write_text(json.dumps(receipt,indent=2)+'\n',encoding='utf-8');pending.replace(receipt_path)
print(json.dumps(receipt))
