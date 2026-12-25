// ES2D Turbo Version v1.7.0 - textured quad shader for UI images (the layout
// thumbnails on the STYLE screen). Same constant buffer layout as
// delta_console_shader.fx so the engine's ConsoleShaders state class can
// drive it, but it samples all four channels of the texture instead of the
// font atlas' red coverage channel.
Texture2D txDiffuse : register( t0 );
SamplerState samLinear : register( s0 );

struct VS_OUTPUT {
	float4 Pos : SV_POSITION;
	float2 TexCoord : TEXCOORD0;
	float4 Color: COLOR;
};

struct VS_INPUT_IMAGE {
	float2 Pos : POSITION;
	float2 TexCoord : TEXCOORD0;
	float4 Color : COLOR;
};

cbuffer ScreenVariables : register(b0) {
	matrix CameraView;
	matrix Projection;
};

cbuffer ObjectVariables : register(b1) {
	float4 MulCol;
	float2 TexOffset;
	float2 TexScale;
};

VS_OUTPUT VS_IMAGE(VS_INPUT_IMAGE input) {
	float4 inputPos = float4(input.Pos, -1.0f, 1.0f);

	VS_OUTPUT output = (VS_OUTPUT) 0;
	inputPos = mul(inputPos, CameraView);
	inputPos = mul(inputPos, Projection);

	output.Pos = inputPos;
	output.TexCoord = (input.TexCoord * TexScale) + TexOffset;
	output.Color = input.Color;

	return output;
}

float4 PS_IMAGE(VS_OUTPUT input) : SV_Target {
	float4 c = txDiffuse.Sample(samLinear, input.TexCoord);
	return c * MulCol * input.Color;
}
