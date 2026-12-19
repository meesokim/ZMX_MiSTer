struct colorpalette {
	uint8_t r;
	uint8_t g;
	uint8_t b;
	uint8_t a;
} msxpalette[] = {
	{   0,   0,   0, 255 },
	{   0,   0,   0, 255 },
	{  62, 184,  73, 255 },
	{ 116, 208, 125, 255 },
	{  89,  85, 224, 255 },
	{ 128, 118, 241, 255 },
	{ 185,  94,  81, 255 },
	{ 101, 219, 239, 255 },
	{ 219, 101,  89, 255 },
	{ 255, 137, 125, 255 },
	{ 204, 195,  94, 255 },
	{ 222, 208, 135, 255 },
	{  58, 162,  65, 255 },
	{ 183, 102, 181, 255 },
	{ 204, 204, 204, 255 },
	{ 255, 255, 255, 255 }	
};

class Video99x8base 
{
public:
    Video99x8base()
    {
      setPallete((uint8_t *)msxpalette);
    }
    virtual void write(uint8_t port, uint8_t value) ;
    virtual uint8_t read(uint8_t port);
    virtual void update();
    virtual void setPallete(uint8_t *colors);
};

