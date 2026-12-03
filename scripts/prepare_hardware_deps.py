"""Create a portable Opus ESP-IDF component from the SAME pinned phone source."""
from pathlib import Path
import re,subprocess
root=Path(__file__).resolve().parents[1]
opus=root/'vendor/opus'
assert subprocess.check_output(['git','-C',str(opus),'rev-parse','HEAD'],text=True).strip()=='ddbe48383984d56acd9e1ab6a090c54ca6b735a6'
sources=[]
for filename,names in [('opus_sources.mk',['OPUS_SOURCES']),('celt_sources.mk',['CELT_SOURCES']),('silk_sources.mk',['SILK_SOURCES','SILK_SOURCES_FIXED'])]:
 text=(opus/filename).read_text().replace('\\\n',' ')
 for name in names:
  found=re.search(r'^'+name+r'\s*=([^\n]+)',text,re.M);assert found,name
  sources += found[1].split()
assert len(sources)>100
cm='idf_component_register(SRCS\n'+''.join(' "${CMAKE_SOURCE_DIR}/vendor/opus/'+s+'"\n' for s in sources)+''' INCLUDE_DIRS "${CMAKE_SOURCE_DIR}/vendor/opus/include"
 PRIV_INCLUDE_DIRS "${CMAKE_SOURCE_DIR}/vendor/opus" "${CMAKE_SOURCE_DIR}/vendor/opus/celt" "${CMAKE_SOURCE_DIR}/vendor/opus/silk" "${CMAKE_SOURCE_DIR}/vendor/opus/silk/fixed")
target_compile_definitions(${COMPONENT_LIB} PRIVATE OPUS_BUILD FIXED_POINT DISABLE_FLOAT_API USE_ALLOCA)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wno-error -Wno-unused-function)
'''
(root/'components/teo_opus/CMakeLists.txt').write_text(cm)
print('Pinned portable Opus:',len(sources),'C sources')
