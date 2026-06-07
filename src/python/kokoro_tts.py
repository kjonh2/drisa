"""
Kokoro TTS helper - generates audio from text and plays it
Optimized: loads model once, reuses across calls
"""

import os
os.environ['HF_HOME'] = 'C:/Users/kjonh/.cache/huggingface'

import sys
import tempfile
import subprocess

# Global pipeline (loaded once)
_pipeline = None

def get_pipeline():
    global _pipeline
    if _pipeline is None:
        print("Loading Kokoro model...", file=sys.stderr)
        from kokoro import KPipeline
        _pipeline = KPipeline(lang_code='p', repo_id='hexgrad/Kokoro-82M')
        print("Kokoro model loaded.", file=sys.stderr)
    return _pipeline

def speak(text):
    """Generate audio with Kokoro and play it"""
    import soundfile as sf
    import time
    
    pipeline = get_pipeline()
    
    start = time.time()
    for i, (gs, ps, audio) in enumerate(pipeline(text, voice='af_heart')):
        tmp = tempfile.NamedTemporaryFile(suffix='.wav', delete=False)
        tmp_path = tmp.name
        tmp.close()
        
        sf.write(tmp_path, audio, 24000)
        elapsed = time.time() - start
        print(f"Audio generated in {elapsed:.2f}s", file=sys.stderr)
        
        # Play the audio file
        os.startfile(tmp_path)
        break

if __name__ == '__main__':
    if len(sys.argv) > 1:
        text = ' '.join(sys.argv[1:])
        speak(text)
