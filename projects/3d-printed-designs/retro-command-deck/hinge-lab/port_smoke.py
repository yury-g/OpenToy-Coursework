from playwright.sync_api import sync_playwright
import sys,pathlib,os,tempfile
d=pathlib.Path(sys.argv[2] if len(sys.argv)>2 else tempfile.mkdtemp())
d.mkdir(exist_ok=True,parents=True)
with sync_playwright() as pw:
 b=pw.chromium.launch(executable_path=os.environ.get('CHROME'),args=['--enable-unsafe-swiftshader','--use-angle=swiftshader'])
 p=b.new_page(viewport={'width':1320,'height':948})
 err=[]
 p.on('response',lambda r:err.append(r.url) if r.status>=400 else None)
 p.on('pageerror',lambda e:err.append(str(e)))
 p.on('console',lambda m:print(m.type,m.text[:200],flush=True) if m.type=='error' else None)
 p.goto(sys.argv[1],wait_until='networkidle')
 p.wait_for_function("document.querySelector('#note').innerText.includes('Drag')")
 def snap(name):
  p.wait_for_timeout(250)
  p.screenshot(path=d/(name+'.png'))
 snap('overview')
 assert p.locator('#rows button').count()==8
 print(p.inner_text('#detail'),flush=True)
 for name in ['back','usb','bus','top','sd','all']:
  p.click('[data-v='+name+']');snap(name)
 for i in range(8):
  p.locator('#rows button').nth(i).click()
  p.locator('#travel').fill('100')
  assert float(p.inner_text('#mm').split()[0])>0
  p.locator('#travel').fill('0')
 p.click('#pull')
 p.wait_for_function("document.querySelector('#mm').textContent=='9.0 mm'")
 p.select_option('#width','wide')
 p.click('#focus');snap('battery')
 p.select_option('#frame',index=1)
 p.select_option('#leads',index=1)
 p.locator('#rows button').nth(3).click()
 assert 'None' in p.inner_text('#detail')
 p.click('#fit')
 p.select_option('#leads',index=2)
 assert p.is_disabled('#pull')
 p.click('#zones');snap('bare')
 for i in range(6):
  p.locator('#extras button').nth(i).click()
  assert 'clears' in p.inner_text('#msg')
 p.click('#fit');p.select_option('#leads',index=0)
 p.locator('#rows button').nth(0).click()
 p.set_viewport_size({'width':390,'height':844})
 snap('mobile')
 assert p.evaluate("document.documentElement.scrollWidth<=innerWidth")
 assert not err,err
 print('Ports passed')
 b.close()
